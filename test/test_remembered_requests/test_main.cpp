// Which of the things asked through the page or by voice comes back after a power cut.
#include <unity.h>

#include <map>
#include <string>
#include <vector>

#include "live/PictureMemory.h"
#include "live/PlaylistRepository.h"
#include "live/PresetRepository.h"
#include "live/runtime/LiveProgramService.h"
#include "live/runtime/PlaylistScheduler.h"
#include "storage/IFileStore.h"
#include "web/JsonText.h"
#include "web/LiveApi.h"
#include "web/PlaylistApi.h"
#include "web/PresetApi.h"

namespace {

using lamp::live::Picture;

// What the speaker sends to switch the lamp off.
const char* const kDark = "effect \"off\"\n\nclock {\n  enabled = 0\n}";

std::string makeDot(const std::string& name) {
  return "effect \"" + name + "\"\nsprite dot {\n  bitmap \"\"\"\n#\n  \"\"\"\n}\n" +
         "layer one {\n  use dot\n  color rgb(200, 40, 10)\n  x = 1\n  y = 2\n  scale = 1\n" +
         "  visible = 1\n}\n";
}

class MemoryFileStore : public lamp::storage::IFileStore {
 public:
  bool isReady() const override {
    return true;
  }
  bool writeText(const std::string& path, const std::string& content) override {
    files[path] = content;
    return true;
  }
  bool readText(const std::string& path, std::string& content) const override {
    const auto found = files.find(path);
    if (found == files.end()) {
      return false;
    }
    content = found->second;
    return true;
  }
  bool remove(const std::string& path) override {
    return files.erase(path) > 0;
  }
  std::vector<std::string> list(const std::string& prefix) const override {
    std::vector<std::string> paths;
    for (const auto& file : files) {
      if (file.first.rfind(prefix, 0) == 0) {
        paths.push_back(file.first);
      }
    }
    return paths;
  }

  std::map<std::string, std::string> files;
};

struct Lamp {
  Lamp() {
    for (const char* id : {"warm", "cool"}) {
      lamp::live::PresetModel preset;
      preset.id = id;
      preset.name = id;
      preset.source = makeDot(id);
      presets.save(preset);
    }
    lamp::live::PlaylistModel playlist;
    playlist.id = "evening";
    playlist.name = "Evening";
    playlist.repeat = true;
    for (const char* id : {"warm", "cool"}) {
      lamp::live::PlaylistEntry entry;
      entry.presetId = id;
      entry.durationSec = 5;
      entry.enabled = true;
      playlist.entries.push_back(entry);
    }
    playlists.save(playlist);
  }

  int run(const std::string& source) {
    return lamp::web::handleLiveRunRequest(program, memory,
                                           "{\"source\":\"" + lamp::web::escapeJson(source) + "\"}")
        .statusCode;
  }
  int activate(const std::string& id) {
    return lamp::web::handleActivatePresetRequest(presets, program, memory, id).statusCode;
  }
  int startPlaylist(const std::string& id) {
    std::vector<lamp::live::Diagnostic> diagnostics;
    return lamp::web::handleStartPlaylistRequest(playlists, presets, scheduler, program, memory, id,
                                                 diagnostics)
        .statusCode;
  }
  int stopPlaylist() {
    return lamp::web::handleStopPlaylistRequest(scheduler, program, memory).statusCode;
  }

  void work(uint32_t seconds) {
    std::vector<lamp::live::Diagnostic> diagnostics;
    for (uint32_t step = 0; step < seconds * 10; ++step) {
      nowMs += 100;
      scheduler.syncWithRuntime(program);
      scheduler.advance(100, presets, program, diagnostics);
      memory.tick(nowMs);
    }
  }

  Picture afterPowerCut() {
    return lamp::live::PictureMemory(fileStore).recall();
  }

  MemoryFileStore fileStore;
  lamp::live::PresetRepository presets{fileStore};
  lamp::live::PlaylistRepository playlists{fileStore};
  lamp::live::runtime::LiveProgramService program;
  lamp::live::runtime::PlaylistScheduler scheduler;
  lamp::live::PictureMemory memory{fileStore};
  uint32_t nowMs = 0;
};

void assertPicture(Picture::Kind kind, const std::string& content, const Picture& actual) {
  TEST_ASSERT_EQUAL_INT(static_cast<int>(kind), static_cast<int>(actual.kind));
  TEST_ASSERT_EQUAL_STRING(content.c_str(), actual.content.c_str());
}

void test_drawing_that_is_saved_nowhere_comes_back() {
  Lamp lamp;
  TEST_ASSERT_EQUAL_INT(200, lamp.run(makeDot("Жираф \"ест\" листья")));
  lamp.work(11);
  assertPicture(Picture::Kind::kSource, makeDot("Жираф \"ест\" листья"), lamp.afterPowerCut());
}

void test_preset_comes_back() {
  Lamp lamp;
  TEST_ASSERT_EQUAL_INT(200, lamp.activate("cool"));
  lamp.work(11);
  assertPicture(Picture::Kind::kPreset, "cool", lamp.afterPowerCut());
}

void test_what_was_refused_is_not_remembered() {
  Lamp lamp;
  TEST_ASSERT_EQUAL_INT(200, lamp.activate("cool"));
  TEST_ASSERT_EQUAL_INT(400, lamp.run("effect \"broken\"\nlayer x {\n  rotate = 45\n}\n"));
  TEST_ASSERT_EQUAL_INT(404, lamp.activate("missing"));
  TEST_ASSERT_EQUAL_INT(404, lamp.startPlaylist("missing"));
  lamp.work(11);
  assertPicture(Picture::Kind::kPreset, "cool", lamp.afterPowerCut());
}

void test_lamp_that_was_switched_off_comes_back_with_its_last_picture() {
  Lamp lamp;
  TEST_ASSERT_EQUAL_INT(200, lamp.activate("cool"));
  lamp.work(3);
  TEST_ASSERT_EQUAL_INT(200, lamp.run(kDark));
  lamp.work(60);
  assertPicture(Picture::Kind::kPreset, "cool", lamp.afterPowerCut());
}

void test_playlist_comes_back_as_a_playlist_whatever_it_shows() {
  Lamp lamp;
  TEST_ASSERT_EQUAL_INT(200, lamp.startPlaylist("evening"));
  lamp.work(32);
  assertPicture(Picture::Kind::kPlaylist, "evening", lamp.afterPowerCut());
}

void test_stopped_playlist_leaves_the_picture_that_was_on() {
  Lamp lamp;
  TEST_ASSERT_EQUAL_INT(200, lamp.startPlaylist("evening"));
  lamp.work(7);
  TEST_ASSERT_EQUAL_STRING("cool", lamp.program.state().activePresetId.c_str());
  TEST_ASSERT_EQUAL_INT(200, lamp.stopPlaylist());
  lamp.work(11);
  assertPicture(Picture::Kind::kPreset, "cool", lamp.afterPowerCut());
}

void test_stopping_a_playlist_that_does_not_run_changes_nothing() {
  Lamp lamp;
  TEST_ASSERT_EQUAL_INT(200, lamp.run(makeDot("drawing")));
  TEST_ASSERT_EQUAL_INT(200, lamp.stopPlaylist());
  lamp.work(11);
  assertPicture(Picture::Kind::kSource, makeDot("drawing"), lamp.afterPowerCut());
}

}  // namespace

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_drawing_that_is_saved_nowhere_comes_back);
  RUN_TEST(test_preset_comes_back);
  RUN_TEST(test_what_was_refused_is_not_remembered);
  RUN_TEST(test_lamp_that_was_switched_off_comes_back_with_its_last_picture);
  RUN_TEST(test_playlist_comes_back_as_a_playlist_whatever_it_shows);
  RUN_TEST(test_stopped_playlist_leaves_the_picture_that_was_on);
  RUN_TEST(test_stopping_a_playlist_that_does_not_run_changes_nothing);
  return UNITY_END();
}
