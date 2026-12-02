#pragma once

#include <Arduino.h>

// Drives the battery LED: steady when good, slow flash when low, fast flash when critical.
namespace battery {
void begin();
void update(uint32_t now);
}
