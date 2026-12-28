#pragma once

#include <stddef.h>
#include <stdlib.h>

#include <new>

// The heap of a lamp, for a test: a request through `new (std::nothrow) T[n]` larger than the
// limit is refused, as the chip refuses it when it has no piece that big, and the largest request
// is remembered. Include in one file of a test only: it replaces the global array operators.
namespace testheap {

size_t limit = static_cast<size_t>(-1);
size_t largest = 0;
size_t refused = 0;
size_t granted = 0;

class Limit {
 public:
  explicit Limit(size_t bytes) {
    limit = bytes;
    largest = 0;
    refused = 0;
    granted = 0;
  }
  ~Limit() { limit = static_cast<size_t>(-1); }
  Limit(const Limit&) = delete;
  Limit& operator=(const Limit&) = delete;
};

}  // namespace testheap

void* operator new[](size_t size, const std::nothrow_t&) noexcept {
  if (size > testheap::largest) testheap::largest = size;
  if (size > testheap::limit) {
    ++testheap::refused;
    return nullptr;
  }
  void* p = malloc(size == 0 ? 1 : size);
  if (p) ++testheap::granted;
  return p;
}

void* operator new[](size_t size) {
  void* pointer = malloc(size == 0 ? 1 : size);
  if (pointer == nullptr) throw std::bad_alloc();
  return pointer;
}

void operator delete[](void* pointer) noexcept { free(pointer); }
void operator delete[](void* pointer, size_t) noexcept { free(pointer); }
void operator delete[](void* pointer, const std::nothrow_t&) noexcept { free(pointer); }
