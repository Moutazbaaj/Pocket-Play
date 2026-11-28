#pragma once

#include <stddef.h>

// Keep the most recent notices through a short burst without allocating on radio tasks.
// Callers that share a queue between tasks provide their own lock.
template <typename Notice, size_t capacity = 4>
class NotificationQueue {
 public:
  void push(const Notice &notice) {
    if (count == capacity) pop();
    values[(first + count) % capacity] = notice;
    ++count;
  }

  Notice pop() {
    if (!count) return {};
    const Notice notice = values[first];
    first = (first + 1) % capacity;
    --count;
    return notice;
  }

  void clear() { first = count = 0; }

 private:
  static_assert(capacity > 0);
  Notice values[capacity]{};
  size_t first = 0;
  size_t count = 0;
};
