#include "Crypto.h"

#include <esp_system.h>
#include <mbedtls/md.h>

#include <array>
#include <cstring>
#include <vector>

namespace {
char nibbleToHex(const uint8_t value) { return value < 10 ? '0' + value : 'a' + (value - 10); }

int hexToNibble(const char value) {
  if (value >= '0' && value <= '9') return value - '0';
  if (value >= 'a' && value <= 'f') return value - 'a' + 10;
  if (value >= 'A' && value <= 'F') return value - 'A' + 10;
  return -1;
}

String bytesToHex(const uint8_t* bytes, const size_t size) {
  String output;
  output.reserve(size * 2);
  for (size_t i = 0; i < size; ++i) {
    output += nibbleToHex(static_cast<uint8_t>(bytes[i] >> 4U));
    output += nibbleToHex(static_cast<uint8_t>(bytes[i] & 0x0FU));
  }
  return output;
}

bool decodeHex(const char* input, std::vector<uint8_t>& output) {
  if (input == nullptr) return false;
  const size_t length = std::strlen(input);
  if (length == 0 || (length % 2) != 0) return false;

  output.resize(length / 2);
  for (size_t i = 0; i < length; i += 2) {
    const int high = hexToNibble(input[i]);
    const int low = hexToNibble(input[i + 1]);
    if (high < 0 || low < 0) return false;
    output[i / 2] = static_cast<uint8_t>((high << 4) | low);
  }
  return true;
}
}  // namespace

namespace local_crypto {

bool sha256Hex(const uint8_t* data, const size_t size, String& outputHex) {
  std::array<uint8_t, 32> digest{};
  const uint8_t empty = 0;
  const uint8_t* source = data != nullptr ? data : &empty;
  const mbedtls_md_info_t* info = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
  if (info == nullptr) return false;
  if (mbedtls_md(info, source, size, digest.data()) != 0) return false;
  outputHex = bytesToHex(digest.data(), digest.size());
  return true;
}

bool hmacSha256Hex(const char* keyHex, const String& message, String& outputHex) {
  std::vector<uint8_t> key;
  if (!decodeHex(keyHex, key) || key.size() < 32) return false;

  const mbedtls_md_info_t* info = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
  if (info == nullptr) return false;

  std::array<uint8_t, 32> digest{};
  const int result = mbedtls_md_hmac(
      info, key.data(), key.size(),
      reinterpret_cast<const unsigned char*>(message.c_str()), message.length(), digest.data());
  if (result != 0) return false;

  outputHex = bytesToHex(digest.data(), digest.size());
  return true;
}

bool randomHex(const size_t byteCount, String& outputHex) {
  if (byteCount == 0 || byteCount > 64) return false;
  std::array<uint8_t, 64> random{};
  esp_fill_random(random.data(), byteCount);
  outputHex = bytesToHex(random.data(), byteCount);
  return true;
}

bool isLowerHex(const String& value, const size_t expectedLength) {
  if (expectedLength != 0 && value.length() != expectedLength) return false;
  for (size_t i = 0; i < value.length(); ++i) {
    const char c = value[i];
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
  }
  return value.length() > 0;
}

bool constantTimeEquals(const String& left, const String& right) {
  const size_t leftLength = left.length();
  const size_t rightLength = right.length();
  const size_t maximum = leftLength > rightLength ? leftLength : rightLength;
  uint8_t difference = static_cast<uint8_t>(leftLength ^ rightLength);
  for (size_t i = 0; i < maximum; ++i) {
    const uint8_t leftByte = i < leftLength ? static_cast<uint8_t>(left[i]) : 0;
    const uint8_t rightByte = i < rightLength ? static_cast<uint8_t>(right[i]) : 0;
    difference |= static_cast<uint8_t>(leftByte ^ rightByte);
  }
  return difference == 0;
}

}  // namespace local_crypto
