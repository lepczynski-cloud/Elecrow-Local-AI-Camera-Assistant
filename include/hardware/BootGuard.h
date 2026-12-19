#pragma once
#include <Arduino.h>
namespace boot_guard {
void begin();
void markStable();
bool safeMode();
uint32_t rapidResetCount();
const char* resetReasonName();
}
