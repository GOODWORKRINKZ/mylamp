#pragma once

#include <stddef.h>

#include <memory>
#include <new>

namespace lamp {

// Whether the heap, as it is now, still has room for the network: a page, a picture sent to the
// screen. The board gives its own answer at start; until then there is always room.
using NetworkRoomCheck = bool (*)();
inline NetworkRoomCheck& networkRoomCheck() {
  static NetworkRoomCheck check = nullptr;
  return check;
}

// A buffer that grows on demand and, unlike std::vector, says when the heap has no room for it.
// The firmware is built without exceptions, where a failed allocation of a vector is
// std::abort(): a picture that needs too much would restart the lamp. Whoever asks for a buffer
// here does without it instead. New elements are zero.
template <typename T>
class ScratchBuffer {
 public:
  // False when there is no room for `count` elements; the buffer is empty then. The old contents
  // are given back first: both at once may be exactly what does not fit.
  bool reserve(size_t count) {
    if (count <= capacity_) return true;
    release();
    data_.reset(new (std::nothrow) T[count]());
    if (!data_) return false;
    capacity_ = count;
    return true;
  }

  // For what is kept from one frame to the next: the network has to have its room as well. A
  // picture that takes the rest of the heap cuts the lamp off, and nobody can send it another.
  bool reserveForLong(size_t count) {
    if (count <= capacity_) return true;
    if (!reserve(count)) return false;
    if (networkRoomCheck() == nullptr || networkRoomCheck()()) return true;
    release();
    return false;
  }

  void release() {
    data_.reset();
    capacity_ = 0;
  }

  T* data() const { return data_.get(); }
  T& operator[](size_t index) const { return data_[index]; }
  size_t capacity() const { return capacity_; }

 private:
  std::unique_ptr<T[]> data_;
  size_t capacity_ = 0;
};

}  // namespace lamp
