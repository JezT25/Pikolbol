#pragma once

#include <Arduino.h>

// Fixed-size FIFO with one producer and one consumer. The producer may run in a
// callback (ESP-NOW) while the consumer runs in loop(); a full queue drops new items.
template <typename T, uint8_t Capacity>
class RingQueue {
public:
  bool push(const T& item) {
    const uint8_t nextHead = (head_ + 1) % Capacity;
    if (nextHead == tail_) {
      return false;
    }
    items_[head_] = item;
    head_ = nextHead;
    return true;
  }

  bool pop(T& item) {
    if (tail_ == head_) {
      return false;
    }
    item = items_[tail_];
    tail_ = (tail_ + 1) % Capacity;
    return true;
  }

private:
  T items_[Capacity];
  volatile uint8_t head_ = 0;
  volatile uint8_t tail_ = 0;
};
