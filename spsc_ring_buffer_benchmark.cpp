#include <pthread.h>
#include <pthread/qos.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>

#include "naive_ring_buffer.h"
#include "spsc_ring_buffer.h"

using Clock = std::chrono::steady_clock;

void prefer_performance_cores() {
  pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
}

template <typename Queue>
void measure_throughput() {
  constexpr uint64_t message_count = 100'000'000;
  Queue queue;
  std::atomic<bool> start_signal{false};

  std::thread consumer([&] {
    prefer_performance_cores();
    while (!start_signal.load(std::memory_order_acquire)) {
    }

    uint64_t received_value;
    uint64_t expected_value = 0;
    while (expected_value < message_count) {
      if (queue.try_pop(received_value)) {
        if (received_value != expected_value) {
          std::printf("Out of order: expected %" PRIu64 ", got %" PRIu64 "\n",
                      expected_value, received_value);
          std::abort();
        }
        ++expected_value;
      }
    }
  });

  prefer_performance_cores();
  auto start_time = Clock::now();
  start_signal.store(true, std::memory_order_release);

  for (uint64_t next_value = 0; next_value < message_count;) {
    if (queue.try_push(next_value)) {
      ++next_value;
    }
  }
  consumer.join();

  double elapsed_seconds =
      std::chrono::duration<double>(Clock::now() - start_time).count();
  std::printf("Throughput: %.1f million messages/s\n",
              message_count / elapsed_seconds / 1e6);
}

template <typename Queue>
void measure_round_trip_latency() {
  constexpr int measured_iterations = 10'000;
  constexpr int warmup_iterations = 10'000;
  constexpr int total_iterations = measured_iterations + warmup_iterations;

  Queue request_queue;
  Queue response_queue;

  std::thread echo([&] {
    prefer_performance_cores();
    uint64_t message;
    for (int iteration = 0; iteration < total_iterations; ++iteration) {
      while (!request_queue.try_pop(message)) {
      }
      while (!response_queue.try_push(message)) {
      }
    }
  });

  prefer_performance_cores();
  std::vector<uint64_t> round_trip_nanoseconds;
  round_trip_nanoseconds.reserve(measured_iterations);

  uint64_t reply;
  for (int iteration = 0; iteration < total_iterations; ++iteration) {
    auto send_time = Clock::now();
    while (!request_queue.try_push(static_cast<uint64_t>(iteration))) {
    }
    while (!response_queue.try_pop(reply)) {
    }
    auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
        Clock::now() - send_time);

    if (iteration >= warmup_iterations) {
      round_trip_nanoseconds.push_back(elapsed.count());
    }
  }
  echo.join();

  std::sort(round_trip_nanoseconds.begin(), round_trip_nanoseconds.end());
  auto percentile = [&](double fraction) {
    return round_trip_nanoseconds[static_cast<size_t>(
        fraction * (round_trip_nanoseconds.size() - 1))];
  };

  std::printf("Round trip (ns): p50 %" PRIu64 ", p99 %" PRIu64
              ", p99.9 %" PRIu64 ", max %" PRIu64 "\n",
              percentile(0.50), percentile(0.99), percentile(0.999),
              round_trip_nanoseconds.back());
}

template <typename Queue>
void run_benchmarks(const char* name) {
  std::printf("== %s ==\n", name);
  measure_throughput<Queue>();
  measure_round_trip_latency<Queue>();
}

int main() {
  run_benchmarks<SpscRingBuffer<uint64_t, 1024>>("lock-free");
  run_benchmarks<NaiveRingBuffer<uint64_t, 1024>>("mutex");
}