#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <utility>

class OwnedBuffer {
 public:
  OwnedBuffer() = default;
  OwnedBuffer(uint8_t* data, size_t size) : data_(data), size_(size) {}
  ~OwnedBuffer() { reset(); }

  OwnedBuffer(const OwnedBuffer&) = delete;
  OwnedBuffer& operator=(const OwnedBuffer&) = delete;

  OwnedBuffer(OwnedBuffer&& other) noexcept { *this = std::move(other); }
  OwnedBuffer& operator=(OwnedBuffer&& other) noexcept {
    if (this != &other) {
      reset();
      data_ = other.data_;
      size_ = other.size_;
      other.data_ = nullptr;
      other.size_ = 0;
    }
    return *this;
  }

  uint8_t* data() { return data_; }
  const uint8_t* data() const { return data_; }
  size_t size() const { return size_; }
  bool empty() const { return data_ == nullptr || size_ == 0; }
  explicit operator bool() const { return !empty(); }

  void reset(uint8_t* data = nullptr, size_t size = 0) {
    if (data_ != nullptr) std::free(data_);
    data_ = data;
    size_ = size;
  }

  uint8_t* release() {
    uint8_t* result = data_;
    data_ = nullptr;
    size_ = 0;
    return result;
  }

 private:
  uint8_t* data_ = nullptr;
  size_t size_ = 0;
};
