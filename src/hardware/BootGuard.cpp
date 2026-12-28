#include "hardware/BootGuard.h"
#include <esp_system.h>
#include <esp_timer.h>
#include <esp_attr.h>
namespace boot_guard {
namespace {
RTC_NOINIT_ATTR uint32_t gMagic;
RTC_NOINIT_ATTR uint32_t gRapidResets;
RTC_NOINIT_ATTR uint64_t gLastBootRtcUs;
bool gSafe=false;
constexpr uint32_t kMagic=0x454C4341UL;
const char* name(esp_reset_reason_t r) {
 switch(r){
  case ESP_RST_POWERON:return "power-on"; case ESP_RST_EXT:return "external reset";
  case ESP_RST_SW:return "software reset"; case ESP_RST_PANIC:return "panic";
  case ESP_RST_INT_WDT:return "interrupt watchdog"; case ESP_RST_TASK_WDT:return "task watchdog";
  case ESP_RST_WDT:return "watchdog"; case ESP_RST_BROWNOUT:return "brownout";
  case ESP_RST_DEEPSLEEP:return "deep sleep"; case ESP_RST_USB:return "USB"; default:return "other";
 }
}
}
void begin(){
 const esp_reset_reason_t r=esp_reset_reason();
 const uint64_t now=esp_timer_get_time();
 if(gMagic!=kMagic || r==ESP_RST_POWERON || r==ESP_RST_BROWNOUT){gMagic=kMagic;gRapidResets=0;gLastBootRtcUs=now;}
 else {++gRapidResets;gLastBootRtcUs=now;}
 gSafe=gRapidResets>=2;
 Serial.printf("[boot] reset=%s rapid-reset-count=%lu safe-mode=%s\n",name(r),static_cast<unsigned long>(gRapidResets),gSafe?"yes":"no");
}
void markStable(){gRapidResets=0;gSafe=false;}
bool safeMode(){return gSafe;}
uint32_t rapidResetCount(){return gRapidResets;}
const char* resetReasonName(){return name(esp_reset_reason());}
}
