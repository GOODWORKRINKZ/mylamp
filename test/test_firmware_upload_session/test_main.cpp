#include <unity.h>

#include <string>
#include <vector>

#include "../support/FirmwareImageSample.h"
#include "update/FirmwareUploadSession.h"

namespace {

using lamp::test::buildFirmwareImage;
using lamp::update::FirmwareUploadSession;

class RecordingWriter final : public lamp::update::IFirmwareWriter {
 public:
  bool begin(size_t expectedSize, std::string& error) override {
    ++begun;
    size = expectedSize;
    if (failBegin) {
      error = "firmware-too-large";
      return false;
    }
    return true;
  }

  bool write(const uint8_t* data, size_t length, std::string& error) override {
    if (failWrite) {
      error = "ota-write-failed";
      return false;
    }
    written.insert(written.end(), data, data + length);
    return true;
  }

  bool finish(const std::string& expectedSha256, std::string& error) override {
    TEST_ASSERT_TRUE(expectedSha256.empty());
    if (failFinish) {
      error = "ota-end-failed";
      return false;
    }
    ++finished;
    return true;
  }

  void abort() override { ++aborted; }

  int begun = 0;
  int finished = 0;
  int aborted = 0;
  size_t size = 0;
  bool failBegin = false;
  bool failWrite = false;
  bool failFinish = false;
  std::vector<uint8_t> written;
};

// Sends the file the way the web server does; returns the error code, empty after a success.
std::string upload(FirmwareUploadSession& session, const std::vector<uint8_t>& file, size_t step) {
  std::string error;
  if (!session.begin(file.size(), error)) {
    return error;
  }
  for (size_t offset = 0; offset < file.size(); offset += step) {
    const size_t length = file.size() - offset < step ? file.size() - offset : step;
    if (!session.write(file.data() + offset, length, error)) {
      return error;
    }
  }
  return session.finish(error) ? std::string() : error;
}

void test_good_file_reaches_the_writer_unchanged() {
  const std::vector<uint8_t> file = buildFirmwareImage();
  for (const size_t step : {1U, 20U, 36U, 1436U, 100000U}) {
    RecordingWriter writer;
    FirmwareUploadSession session(writer);
    TEST_ASSERT_EQUAL_STRING("", upload(session, file, step).c_str());
    TEST_ASSERT_EQUAL_INT(1, writer.finished);
    TEST_ASSERT_EQUAL_INT(0, writer.aborted);
    TEST_ASSERT_EQUAL_UINT32(file.size(), writer.size);
    TEST_ASSERT_TRUE(file == writer.written);
  }
}

void test_wrong_file_does_not_touch_the_slot() {
  RecordingWriter writer;
  FirmwareUploadSession session(writer);
  const std::vector<uint8_t> picture(4000, 0x89);
  TEST_ASSERT_EQUAL_STRING("firmware-bad-header", upload(session, picture, 1436).c_str());
  TEST_ASSERT_EQUAL_INT(0, writer.begun);
  TEST_ASSERT_EQUAL_INT(0, writer.aborted);
}

void test_firmware_of_another_lamp_is_not_started() {
  RecordingWriter writer;
  FirmwareUploadSession session(writer);
  const std::vector<uint8_t> file = buildFirmwareImage("mylamp-hardware=c3-square8x8;", 4000);
  TEST_ASSERT_EQUAL_STRING("firmware-other-hardware", upload(session, file, 1436).c_str());
  TEST_ASSERT_EQUAL_INT(0, writer.finished);
  TEST_ASSERT_EQUAL_INT(1, writer.aborted);
}

void test_size_is_required() {
  RecordingWriter writer;
  FirmwareUploadSession session(writer);
  std::string error;
  TEST_ASSERT_FALSE(session.begin(0, error));
  TEST_ASSERT_EQUAL_STRING("upload-size-missing", error.c_str());
}

void test_nothing_works_without_a_beginning() {
  RecordingWriter writer;
  FirmwareUploadSession session(writer);
  const uint8_t byte = 0xE9;
  std::string error;
  TEST_ASSERT_FALSE(session.write(&byte, 1, error));
  TEST_ASSERT_EQUAL_STRING("upload-not-started", error.c_str());
  TEST_ASSERT_FALSE(session.finish(error));
  TEST_ASSERT_EQUAL_STRING("upload-not-started", error.c_str());
}

void test_empty_and_cut_off_files_are_told_apart() {
  RecordingWriter writer;
  FirmwareUploadSession session(writer);
  std::string error;
  TEST_ASSERT_TRUE(session.begin(100, error));
  TEST_ASSERT_FALSE(session.finish(error));
  TEST_ASSERT_EQUAL_STRING("upload-empty", error.c_str());

  const std::vector<uint8_t> file = buildFirmwareImage();
  TEST_ASSERT_TRUE(session.begin(100, error));
  TEST_ASSERT_TRUE(session.write(file.data(), 10, error));
  TEST_ASSERT_FALSE(session.finish(error));
  TEST_ASSERT_EQUAL_STRING("firmware-bad-header", error.c_str());
}

void test_errors_of_the_writer_are_passed_on() {
  const std::vector<uint8_t> file = buildFirmwareImage();
  {
    RecordingWriter writer;
    writer.failBegin = true;
    FirmwareUploadSession session(writer);
    TEST_ASSERT_EQUAL_STRING("firmware-too-large", upload(session, file, 1436).c_str());
  }
  {
    RecordingWriter writer;
    writer.failWrite = true;
    FirmwareUploadSession session(writer);
    TEST_ASSERT_EQUAL_STRING("ota-write-failed", upload(session, file, 1436).c_str());
  }
  {
    RecordingWriter writer;
    writer.failFinish = true;
    FirmwareUploadSession session(writer);
    TEST_ASSERT_EQUAL_STRING("ota-end-failed", upload(session, file, 1436).c_str());
  }
}

void test_an_interrupted_upload_can_be_repeated() {
  const std::vector<uint8_t> file = buildFirmwareImage();
  RecordingWriter writer;
  FirmwareUploadSession session(writer);
  std::string error;
  TEST_ASSERT_TRUE(session.begin(file.size(), error));
  TEST_ASSERT_TRUE(session.write(file.data(), 1436, error));
  session.abort();
  TEST_ASSERT_EQUAL_INT(1, writer.aborted);
  TEST_ASSERT_FALSE(session.write(file.data(), 1436, error));

  writer.written.clear();
  TEST_ASSERT_EQUAL_STRING("", upload(session, file, 1436).c_str());
  TEST_ASSERT_TRUE(file == writer.written);
}

}  // namespace

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_good_file_reaches_the_writer_unchanged);
  RUN_TEST(test_wrong_file_does_not_touch_the_slot);
  RUN_TEST(test_firmware_of_another_lamp_is_not_started);
  RUN_TEST(test_size_is_required);
  RUN_TEST(test_nothing_works_without_a_beginning);
  RUN_TEST(test_empty_and_cut_off_files_are_told_apart);
  RUN_TEST(test_errors_of_the_writer_are_passed_on);
  RUN_TEST(test_an_interrupted_upload_can_be_repeated);
  return UNITY_END();
}
