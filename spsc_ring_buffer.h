#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <utility>

template <typename T, size_t N>
class SpscRingBuffer {
 private:
  static_assert(N > 0 && (N & (N - 1)) == 0,
                "Buffer size must be a power of 2");

  static constexpr size_t cache_line_size = 128;

  alignas(cache_line_size) std::atomic<size_t> tail_{0};
  size_t cached_head_ = 0;

  alignas(cache_line_size) std::atomic<size_t> head_{0};
  size_t cached_tail_ = 0;

  alignas(cache_line_size) std::array<T, N> buffer_;

 public:
  [[nodiscard]] bool try_push(const T& value);

  [[nodiscard]] bool try_push(T&& value);

  [[nodiscard]] bool try_pop(T& value);
};

template <typename T, size_t N>
bool SpscRingBuffer<T, N>::try_push(const T& value) {
  size_t tail = tail_.load(std::memory_order_relaxed);

  if ((tail - cached_head_) == N) {
    cached_head_ = head_.load(std::memory_order_acquire);
    if ((tail - cached_head_) == N) {
      return false;
    }
  }

  buffer_[tail & (N - 1)] = value;
  tail_.store(tail + 1, std::memory_order_release);

  return true;
}

template <typename T, size_t N>
bool SpscRingBuffer<T, N>::try_push(T&& value) {
  size_t tail = tail_.load(std::memory_order_relaxed);

  if ((tail - cached_head_) == N) {
    cached_head_ = head_.load(std::memory_order_acquire);
    if ((tail - cached_head_) == N) {
      return false;
    }
  }

  buffer_[tail & (N - 1)] = std::move(value);
  tail_.store(tail + 1, std::memory_order_release);

  return true;
}

template <typename T, size_t N>
bool SpscRingBuffer<T, N>::try_pop(T& value) {
  size_t head = head_.load(std::memory_order_relaxed);

  if ((cached_tail_ - head) == 0) {
    cached_tail_ = tail_.load(std::memory_order_acquire);
    if ((cached_tail_ - head) == 0) {
      return false;
    }
  }

  value = std::move(buffer_[head & (N - 1)]);
  head_.store(head + 1, std::memory_order_release);

  return true;
}