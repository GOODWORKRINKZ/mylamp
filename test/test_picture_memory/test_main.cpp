#include <unity.h>

#include <map>
#include <string>
#include <vector>

#include "live/PictureMemory.h"
#include "storage/ContentPaths.h"
#include "storage/IFileStore.h"

namespace {

using lamp::live::Picture;
using lamp::live::PictureMemory;

constexpr uint32_t kSettledMs = PictureMemory::kSettledMs;

class MemoryFileStore : public lamp::storage::IFileStore {
 public:
  bool isReady() const override {
    return ready;
  }

  bool writeText(const std::string& path, const std::string& content) override {
    if (!ready || full) {
      return false;
    }
    ++writes[path];
    files[path] = content;
    return true;
  }

  bool readText(const std::string& path, std::string& content) const override {
    const auto found = files.find(path);
    if (!ready || found == files.end()) {
      return false;
    }
    content = found->second;
    return true;
  }

  bool remove(const std::string& path) override {
    return files.erase(path) > 0;
  }

  std::vector<std::string> list(const std::string&) const override {
    return {};
  }

  bool ready = true;
  bool full = false;
  std::map<std::string, std::string> files;
  std::map<std::string, int> writes;
};

Picture makePicture(Picture::Kind kind, const std::string& content) {
  Picture picture;
  picture.kind = kind;
  picture.content = content;
  return picture;
}

// The lamp goes on working until `untilMs`, 30 frames a second.
void work(PictureMemory& memory, uint32_t fromMs, uint32_t untilMs) {
  for (uint32_t nowMs = fromMs; nowMs - fromMs < untilMs - fromMs; nowMs += 33) {
    memory.tick(nowMs);
  }
  memory.tick(untilMs);
}

// Somebody puts a picture on, and it stays.
void settleOn(MemoryFileStore& fileStore, const Picture& picture) {
  PictureMemory memory(fileStore);
  memory.choose(picture);
  work(memory, 0, 2 * kSettledMs);
}

void assertPicture(const Picture& expected, const Picture& actual) {
  TEST_ASSERT_EQUAL_INT(static_cast<int>(expected.kind), static_cast<int>(actual.kind));
  TEST_ASSERT_EQUAL_STRING(expected.content.c_str(), actual.content.c_str());
}

void assertFactoryPicture(const Picture& actual) {
  assertPicture(Picture(), actual);
}

void test_new_lamp_has_nothing_to_bring_back() {
  MemoryFileStore fileStore;
  assertFactoryPicture(PictureMemory(fileStore).recall());
  TEST_ASSERT_TRUE(fileStore.files.empty());
}

void test_every_kind_of_picture_comes_back() {
  const Picture pictures[] = {
      makePicture(Picture::Kind::kPreset, "nyan-cat"),
      makePicture(Picture::Kind::kPlaylist, "igor-cycle"),
      makePicture(Picture::Kind::kSource,
                  "effect \"Ёлочка\"\n# back\\slash\nclock {\n  enabled = 0\n}\n"),
  };
  for (const Picture& picture : pictures) {
    MemoryFileStore fileStore;
    settleOn(fileStore, picture);
    assertPicture(picture, PictureMemory(fileStore).recall());
  }
}

void test_picture_is_written_down_only_after_it_has_stayed() {
  MemoryFileStore fileStore;
  PictureMemory memory(fileStore);
  memory.choose(makePicture(Picture::Kind::kPreset, "rain"));
  work(memory, 1000, 1000 + kSettledMs - 1);
  TEST_ASSERT_TRUE(fileStore.files.empty());
  memory.tick(1000 + kSettledMs);
  TEST_ASSERT_EQUAL_STRING("{\"preset\":\"rain\"}",
                           fileStore.files[lamp::storage::kLastPicturePath].c_str());
}

void test_skimming_through_pictures_writes_only_the_last_one() {
  MemoryFileStore fileStore;
  PictureMemory memory(fileStore);
  uint32_t nowMs = 0;
  for (const char* id : {"aurora", "comet", "dna", "snake"}) {
    memory.choose(makePicture(Picture::Kind::kPreset, id));
    work(memory, nowMs, nowMs + kSettledMs / 2);
    nowMs += kSettledMs / 2;
  }
  TEST_ASSERT_TRUE(fileStore.files.empty());
  work(memory, nowMs, nowMs + kSettledMs);
  TEST_ASSERT_EQUAL_INT(1, fileStore.writes[lamp::storage::kLastPicturePath]);
  assertPicture(makePicture(Picture::Kind::kPreset, "snake"), PictureMemory(fileStore).recall());
}

void test_same_picture_is_not_written_twice() {
  MemoryFileStore fileStore;
  settleOn(fileStore, makePicture(Picture::Kind::kPreset, "rain"));
  settleOn(fileStore, makePicture(Picture::Kind::kPreset, "rain"));
  TEST_ASSERT_EQUAL_INT(1, fileStore.writes[lamp::storage::kLastPicturePath]);
}

void test_lamp_that_restarts_at_once_shows_the_factory_picture_and_then_tries_again() {
  MemoryFileStore fileStore;
  const Picture bright = makePicture(Picture::Kind::kPreset, "bright");
  settleOn(fileStore, bright);

  PictureMemory first(fileStore);
  assertPicture(bright, first.recall());
  work(first, 0, kSettledMs - 100);  // the supply gives in

  PictureMemory second(fileStore);
  assertFactoryPicture(second.recall());
  work(second, 0, kSettledMs - 100);  // the plug is pulled out just as soon

  assertPicture(bright, PictureMemory(fileStore).recall());
}

void test_start_counts_as_successful_once_the_picture_has_settled() {
  MemoryFileStore fileStore;
  const Picture picture = makePicture(Picture::Kind::kPreset, "rain");
  settleOn(fileStore, picture);
  for (int start = 0; start < 3; ++start) {
    PictureMemory memory(fileStore);
    assertPicture(picture, memory.recall());
    work(memory, 0, 2 * kSettledMs);
    TEST_ASSERT_EQUAL_UINT32(1U, static_cast<uint32_t>(fileStore.files.size()));
  }
}

void test_picture_chosen_right_after_the_start_replaces_the_old_one() {
  MemoryFileStore fileStore;
  settleOn(fileStore, makePicture(Picture::Kind::kPreset, "rain"));
  PictureMemory memory(fileStore);
  memory.recall();
  work(memory, 0, kSettledMs / 2);
  memory.choose(makePicture(Picture::Kind::kPlaylist, "evening"));
  work(memory, kSettledMs / 2, 2 * kSettledMs);
  assertPicture(makePicture(Picture::Kind::kPlaylist, "evening"), PictureMemory(fileStore).recall());
}

void test_clock_of_the_chip_may_wrap_around() {
  MemoryFileStore fileStore;
  PictureMemory memory(fileStore);
  memory.choose(makePicture(Picture::Kind::kPreset, "rain"));
  const uint32_t beforeWrap = UINT32_MAX - kSettledMs / 2;
  work(memory, beforeWrap, beforeWrap + kSettledMs - 1);
  TEST_ASSERT_TRUE(fileStore.files.empty());
  memory.tick(beforeWrap + kSettledMs);
  TEST_ASSERT_EQUAL_UINT32(1U, static_cast<uint32_t>(fileStore.files.size()));
}

void test_damaged_or_foreign_file_means_the_factory_picture() {
  for (const char* content : {"", "{\"preset\":", "[]", "{\"preset\":\"\"}", "{\"other\":\"x\"}",
                              "{\"preset\":5}"}) {
    MemoryFileStore fileStore;
    fileStore.files[lamp::storage::kLastPicturePath] = content;
    assertFactoryPicture(PictureMemory(fileStore).recall());
    TEST_ASSERT_EQUAL_UINT32(1U, static_cast<uint32_t>(fileStore.files.size()));
  }
}

void test_without_room_for_the_mark_the_picture_is_not_risked() {
  MemoryFileStore fileStore;
  settleOn(fileStore, makePicture(Picture::Kind::kPreset, "rain"));
  fileStore.full = true;
  assertFactoryPicture(PictureMemory(fileStore).recall());
}

void test_lamp_without_file_system_works_on() {
  MemoryFileStore fileStore;
  fileStore.ready = false;
  PictureMemory memory(fileStore);
  assertFactoryPicture(memory.recall());
  memory.choose(makePicture(Picture::Kind::kPreset, "rain"));
  work(memory, 0, 3 * kSettledMs);
  TEST_ASSERT_TRUE(fileStore.files.empty());
}

}  // namespace

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_new_lamp_has_nothing_to_bring_back);
  RUN_TEST(test_every_kind_of_picture_comes_back);
  RUN_TEST(test_picture_is_written_down_only_after_it_has_stayed);
  RUN_TEST(test_skimming_through_pictures_writes_only_the_last_one);
  RUN_TEST(test_same_picture_is_not_written_twice);
  RUN_TEST(test_lamp_that_restarts_at_once_shows_the_factory_picture_and_then_tries_again);
  RUN_TEST(test_start_counts_as_successful_once_the_picture_has_settled);
  RUN_TEST(test_picture_chosen_right_after_the_start_replaces_the_old_one);
  RUN_TEST(test_clock_of_the_chip_may_wrap_around);
  RUN_TEST(test_damaged_or_foreign_file_means_the_factory_picture);
  RUN_TEST(test_without_room_for_the_mark_the_picture_is_not_risked);
  RUN_TEST(test_lamp_without_file_system_works_on);
  return UNITY_END();
}
