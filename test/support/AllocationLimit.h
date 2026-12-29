#pragma once

#include <stddef.h>
#include <stdlib.h>

#include <cstddef>
#include <new>

// The heap of a lamp, for a test: a request through `new (std::nothrow) T[n]` larger than the
// single-block limit is refused. The optional second limit bounds the sum of live nothrow
// arrays, so tests can distinguish growing alongside a block from growing in its place. Include in one file of a test only: it replaces the global array operators.
namespace testheap {

size_t limit = static_cast<size_t>(-1);
size_t budget = static_cast<size_t>(-1);
size_t live = 0;
size_t largest = 0;
size_t refused = 0;
size_t granted = 0;

class Limit {
 public:
  explicit Limit(size_t bytes, size_t total = static_cast<size_t>(-1)) {
    limit = bytes;
    budget = total;
    largest = 0;
    refused = 0;
    granted = 0;
  }
  ~Limit() {
    limit = static_cast<size_t>(-1);
    budget = static_cast<size_t>(-1);
  }
  Limit(const Limit&) = delete;
  Limit& operator=(const Limit&) = delete;
};

// Nothrow and throwing arrays share the same delete[]. An aligned prefix records how many
// payload bytes to return to the optional-array budget (zero for a throwing allocation).
struct alignas(std::max_align_t) Charge {
  size_t bytes;
};

inline void* allocate(size_t size, size_t charged) noexcept {
  if (size > static_cast<size_t>(-1) - sizeof(Charge)) return nullptr;
  void* raw = malloc(sizeof(Charge) + size);
  if (!raw) return nullptr;
  Charge* header = ::new (raw) Charge{charged};
  live += charged;
  return header + 1;
}

inline void dispose(void* pointer) noexcept {
  if (!pointer) return;
  Charge* header = static_cast<Charge*>(pointer) - 1;
  live -= header->bytes;
  free(header);
}

}  // namespace testheap

void* operator new[](size_t size, const std::nothrow_t&) noexcept {
  if (size > testheap::largest) testheap::largest = size;
  if (size > testheap::limit || size > testheap::budget || testheap::live > testheap::budget - size) {
    ++testheap::refused;
    return nullptr;
  }
  void* p = testheap::allocate(size, size);
  if (p) ++testheap::granted;
  return p;
}

void* operator new[](size_t size) {
  void* pointer = testheap::allocate(size, 0);
  if (pointer == nullptr) throw std::bad_alloc();
  return pointer;
}

void operator delete[](void* pointer) noexcept { testheap::dispose(pointer); }
void operator delete[](void* pointer, size_t) noexcept { testheap::dispose(pointer); }
void operator delete[](void* pointer, const std::nothrow_t&) noexcept { testheap::dispose(pointer); }
