#pragma once

#include <stddef.h>

#include <memory>
#include <new>

namespace lamp {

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
