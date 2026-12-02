#pragma once

#include <array>
#include <cstddef>
#include <mutex>
#include <utility>

template <typename T, size_t N>
class NaiveRingBuffer {
 private:
  size_t tail_ = 0;
  size_t head_ = 0;

  std::array<T, N> buffer_;
  std::mutex mutex_;

 public:
  [[nodiscard]] bool try_push(const T& value);

  [[nodiscard]] bool try_push(T&& value);

  [[nodiscard]] bool try_pop(T& value);
};

template <typename T, size_t N>
bool NaiveRingBuffer<T, N>::try_push(const T& value) {
  std::scoped_lock<std::mutex> lock(mutex_);

  if ((tail_ - head_) == N) {
    return false;
  }

  buffer_[tail_ % N] = value;
  tail_++;

  return true;
}

template <typename T, size_t N>
bool NaiveRingBuffer<T, N>::try_push(T&& value) {
  std::scoped_lock<std::mutex> lock(mutex_);

  if ((tail_ - head_) == N) {
    return false;
  }

  buffer_[tail_ % N] = std::move(value);
  tail_++;

  return true;
}

template <typename T, size_t N>
bool NaiveRingBuffer<T, N>::try_pop(T& value) {
  std::scoped_lock<std::mutex> lock(mutex_);

  if ((tail_ - head_) == 0) {
    return false;
  }

  value = std::move(buffer_[head_ % N]);
  head_++;

  return true;
}