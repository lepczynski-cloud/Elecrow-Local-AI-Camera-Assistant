#pragma once

#include <Arduino.h>
#include <cstddef>
#include <cstdint>

namespace local_crypto {

bool sha256Hex(const uint8_t* data, size_t size, String& outputHex);
bool hmacSha256Hex(const char* keyHex, const String& message, String& outputHex);
bool randomHex(size_t byteCount, String& outputHex);
bool isLowerHex(const String& value, size_t expectedLength = 0);
bool constantTimeEquals(const String& left, const String& right);

}  // namespace local_crypto
