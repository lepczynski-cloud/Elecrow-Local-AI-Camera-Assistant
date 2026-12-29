#include "GameVoiceCache.h"
#include "Audio.h"
#include <SPIFFS.h>
#include <esp_partition.h>
#include <esp_heap_caps.h>
#include <cstring>
#include <algorithm>

namespace {
constexpr uint32_t kMagic = 0x56495631U; // VIV1, fixed format, not a credential
struct Header { uint64_t key; uint32_t magic, bytes, digest, reserved; };
static_assert(sizeof(Header) == 24, "Unexpected cache header layout");
uint32_t digestBytes(const uint8_t* bytes, size_t size) {
  uint32_t h = 2166136261U;
  for (size_t i=0; i<size; ++i) { h ^= bytes[i]; h *= 16777619U; }
  return h;
}
// Do not format a partition with unknown existing data. The original project
// has an unused, erased 'storage' partition, which can safely be initialized.
bool storageIsBlank() {
  const esp_partition_t* part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
      ESP_PARTITION_SUBTYPE_DATA_SPIFFS, "storage");
  if (!part || part->size < 3U*1024U*1024U) return false;
  uint8_t data[1024];
  for (size_t off=0; off<part->size; off+=sizeof(data)) {
    const size_t n=std::min<size_t>(sizeof(data), part->size-off);
    if (esp_partition_read(part, off, data, n) != ESP_OK) return false;
    for (size_t i=0;i<n;++i) if(data[i]!=0xFF) return false;
    if ((off & 0xFFFFU)==0) delay(1);
  }
  return true;
}
}

uint64_t GameVoiceCache::fingerprint(uint64_t seed, const String& value) {
  for (size_t i=0;i<value.length();++i) { seed^=static_cast<uint8_t>(value[i]); seed*=1099511628211ULL; }
  seed^=0xFFU; return seed*1099511628211ULL;
}
const char* GameVoiceCache::line(bool playful, uint8_t slot) {
  // Stable, short lines: two per outcome, introduction, three final-score tiers.
  static const char* const fun[kCount] = {
    "Ooh, quick hands!", "Nice touch, darling.",
    "Too slow, handsome.", "Oh, you almost had me.",
    "Naughty! Not the red one.", "Hands off that spot, darling.",
    "Catch green. Not red, darling. Ready?",
    "Oh dear. Try me again?", "Not bad, handsome. Again?", "Very smooth. Another round?"};
  static const char* const neutral[kCount] = {
    "Good timing!", "Well done!", "Missed it. Try again.", "A little faster next time.",
    "Red is off limits.", "Remember to tap green.", "Tap green. Avoid red. Ready?",
    "Keep practicing. Play again?", "Nice effort. Play again?", "Excellent reflexes. Play again?"};
  return slot<kCount ? (playful?fun[slot]:neutral[slot]) : "";
}
bool GameVoiceCache::mount() {
  if (mountAttempted_) return mounted_;
  mountAttempted_=true;
  mounted_=SPIFFS.begin(false,"/vivi-cache",4,"storage");
  if (!mounted_ && storageIsBlank()) mounted_=SPIFFS.begin(true,"/vivi-cache",4,"storage");
  if (!mounted_) Serial.println("[game] storage unavailable; RAM cache only, no unknown data erased");
  return mounted_;
}
void GameVoiceCache::select(bool playful, uint64_t key) {
  if (!selected_ || key_!=key || playful_!=playful) {
    for (auto& wav:ram_) wav.reset();
    playful_=playful; key_=key; selected_=true;
  }
  mount();
}
String GameVoiceCache::path(uint8_t slot) const {
  return String(playful_?"/vivi-p-":"/vivi-n-")+String(slot)+".dat";
}
bool GameVoiceCache::readHeader(uint8_t slot, size_t& bytes, uint32_t& digest) {
  if (!mounted_ || !selected_ || slot>=kCount) return false;
  File f=SPIFFS.open(path(slot),FILE_READ);
  Header h{};
  if (!f || f.read(reinterpret_cast<uint8_t*>(&h),sizeof(h))!=sizeof(h) ||
      h.magic!=kMagic || h.key!=key_ || h.reserved!=0 || h.bytes<=44U ||
      h.bytes>kMaxClip || f.size()!=sizeof(h)+h.bytes) return false;
  bytes=h.bytes; digest=h.digest; return true;
}
bool GameVoiceCache::persistent() const {
  if (!mounted_) return false;
  for (const auto& clip : ram_) if (clip) return false;
  return true;
}
bool GameVoiceCache::has(uint8_t slot) {
  if (slot>=kCount) return false;
  if (ram_[slot]) return true;
  size_t bytes=0; uint32_t digest=0;
  return readHeader(slot,bytes,digest);
}
uint8_t GameVoiceCache::count() {
  uint8_t result=0;
  for (uint8_t i=0;i<kCount;++i) if(has(i)) ++result;
  return result;
}
bool GameVoiceCache::load(uint8_t slot, OwnedBuffer& out) {
  out.reset();
  if(slot>=kCount) return false;
  size_t bytes=ram_[slot].size(); uint32_t digest=0;
  if(!bytes && !readHeader(slot,bytes,digest)) return false;
  auto* p=static_cast<uint8_t*>(heap_caps_malloc(bytes,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
  if(!p) return false;
  out.reset(p,bytes);
  if(ram_[slot]) std::memcpy(p,ram_[slot].data(),bytes);
  else {
    File f=SPIFFS.open(path(slot),FILE_READ);
    if(!f || !f.seek(sizeof(Header)) || f.read(p,bytes)!=bytes || digestBytes(p,bytes)!=digest) {
      f.close(); out.reset(); discard(slot); return false;
    }
  }
  if(!Audio::validWav(p,bytes)) { out.reset(); discard(slot); return false; }
  return true;
}
void GameVoiceCache::discard(uint8_t slot) {
  if(slot>=kCount) return;
  ram_[slot].reset();
  if(mounted_) SPIFFS.remove(path(slot));
}
bool GameVoiceCache::store(uint8_t slot, OwnedBuffer&& wav, String& error) {
  if(slot>=kCount) { error="Invalid game voice slot."; return false; }
  if(!Audio::fitCachedSpeech(wav,kMaxClip,error)) return false;
  if(mounted_) {
    // Write only the selected profile's slot. Incomplete writes are ignored
    // by length and digest on next use; never erase the rest of the filesystem.
    String target=path(slot);
    String temp=target+".tmp";
    SPIFFS.remove(temp);
    File f=SPIFFS.open(temp,FILE_WRITE);
    Header h{key_,kMagic,static_cast<uint32_t>(wav.size()),digestBytes(wav.data(),wav.size()),0};
    bool ok=f && f.write(reinterpret_cast<const uint8_t*>(&h),sizeof(h))==sizeof(h) &&
        f.write(wav.data(),wav.size())==wav.size();
    if(f) { f.flush(); f.close(); }
    if(ok) {
      SPIFFS.remove(target);
      ok=SPIFFS.rename(temp,target);
    }
    if(ok) { ram_[slot].reset(); return true; }
    SPIFFS.remove(temp);
    Serial.println("[game] flash write failed; retaining this clip in PSRAM");
  }
  // Bound fallback memory and leave room for subsequent network/audio work.
  if(ESP.getFreePsram()<1536U*1024U) { error="Not enough PSRAM for voice cache."; return false; }
  ram_[slot]=std::move(wav);
  return true;
}
