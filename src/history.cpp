#include "history.h"
#include <esp_timer.h>
#include <math.h>
#include <algorithm>
#include <mutex>

namespace {

constexpr int BUCKETS = 288;        // 24 h
constexpr int BUCKET_SEC = 300;     // 5 min
constexpr uint16_t NO_DATA = 0xFFFF;

std::mutex lock;                    // loop() writes, the web server task reads
uint16_t watts[BUCKETS];
int64_t current = -1;               // bucket number since boot, -1 = nothing yet
float sum = 0;
uint32_t count = 0;

// 64-bit, so unlike millis() it doesn't wrap after 49 days.
int64_t nowSec() { return esp_timer_get_time() / 1000000; }

}  // namespace

void historyUpdate(bool valid, float w) {
  std::lock_guard<std::mutex> guard(lock);
  int64_t bucket = nowSec() / BUCKET_SEC;
  if (current < 0) {
    std::fill(watts, watts + BUCKETS, NO_DATA);
    current = bucket;
  } else if (bucket != current) {
    for (int64_t b = std::max(current + 1, bucket - BUCKETS + 1); b <= bucket; b++) {
      watts[b % BUCKETS] = NO_DATA;
    }
    current = bucket;
    sum = 0;
    count = 0;
  }
  if (valid) {
    sum += w;
    count++;
    // running average of the bucket in progress
    watts[current % BUCKETS] = static_cast<uint16_t>(lroundf(std::min(std::max(sum / count, 0.0f), 65534.0f)));
  }
}

String historyJson() {
  uint16_t copy[BUCKETS];
  int64_t cur, age;
  {
    std::lock_guard<std::mutex> guard(lock);
    cur = current;
    std::copy(watts, watts + BUCKETS, copy);
    age = cur < 0 ? 0 : nowSec() - cur * BUCKET_SEC;
  }
  char buf[64];
  String out;
  out.reserve(BUCKETS * 5 + 64);
  snprintf(buf, sizeof(buf), "{\"bucketSec\":%d,\"ageSec\":%ld,\"watts\":[", BUCKET_SEC, static_cast<long>(age));
  out += buf;
  for (int i = 0; i < BUCKETS; i++) {
    int64_t b = cur - BUCKETS + 1 + i;
    uint16_t v = (cur < 0 || b < 0) ? NO_DATA : copy[b % BUCKETS];
    if (i) out += ",";
    if (v == NO_DATA) {
      out += "null";
    } else {
      snprintf(buf, sizeof(buf), "%u", v);
      out += buf;
    }
  }
  out += "]}";
  return out;
}
