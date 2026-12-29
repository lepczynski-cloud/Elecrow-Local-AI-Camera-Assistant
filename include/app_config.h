#pragma once

#include <cstddef>
#include <cstdint>

#include "generated_version.h"

namespace app_config {

inline constexpr char FIRMWARE_NAME[] = "Elecrow Local AI Camera Assistant";
inline constexpr char FIRMWARE_VERSION[] = LOCAL_VISION_VERSION;

inline constexpr uint32_t WIFI_CONNECT_TIMEOUT_MS = 30000;
inline constexpr uint16_t SERVER_REQUEST_TIMEOUT_MS = 60000;
inline constexpr uint16_t SERVER_HEALTH_TIMEOUT_MS = 8000;
inline constexpr uint32_t SERVER_CONNECT_TIMEOUT_MS = 3500;
inline constexpr uint32_t SERVER_RETRY_INTERVAL_MS = 60000;
inline constexpr uint32_t BUTTON_DEBOUNCE_MS = 55;
inline constexpr uint32_t BUTTON_DOUBLE_CLICK_MS = 450;
inline constexpr uint32_t BUTTON_LONG_PRESS_MS = 5000;
inline constexpr uint32_t CONFIG_PORTAL_TIMEOUT_MS = 5UL * 60UL * 1000UL;

inline constexpr uint32_t AUDIO_SAMPLE_RATE = 16000;
inline constexpr uint32_t AUDIO_RECORD_SECONDS = 6;  // legacy fixed recording path
inline constexpr uint32_t MICROPHONE_WARMUP_MS = 650;
inline constexpr uint32_t MICROPHONE_SPEAK_CUE_MS = 180;
inline constexpr uint32_t VOICE_WAIT_FOR_SPEECH_MS = 20000;
inline constexpr uint32_t VOICE_MAX_UTTERANCE_MS = 12000;
inline constexpr uint32_t VOICE_END_SILENCE_MS = 900;
inline constexpr uint32_t VOICE_MIN_SPEECH_MS = 420;
inline constexpr uint32_t VOICE_PREROLL_MS = 320;
inline constexpr uint32_t CONTINUOUS_LISTEN_DELAY_MS = 350;
inline constexpr uint8_t MAX_UNCLEAR_TRANSCRIPTS = 2;
inline constexpr uint16_t CHAT_MAX_TOKENS = 768;
inline constexpr uint16_t CHAT_RETRY_MAX_TOKENS = 1536;
inline constexpr size_t MAX_CHAT_RESPONSE_BYTES = 64 * 1024;
inline constexpr uint32_t VISION_AUTO_APPLY_MS = 3000;
inline constexpr uint32_t DEFAULT_STANDBY_MS = 2UL * 60UL * 1000UL;
inline constexpr size_t MAX_JPEG_BYTES = 700 * 1024;
inline constexpr size_t MAX_RAW_FRAME_BYTES = 640 * 480 * 2;
inline constexpr size_t MAX_RAW_FRAME_PACKET_BYTES = MAX_RAW_FRAME_BYTES + 12;
inline constexpr size_t MAX_WAV_UPLOAD_BYTES = 512 * 1024;
inline constexpr size_t MAX_WAV_DOWNLOAD_BYTES = 2 * 1024 * 1024;
inline constexpr size_t TTS_CHUNK_BYTES = 240;
inline constexpr size_t MAX_JSON_RESPONSE_BYTES = 24 * 1024;

inline constexpr uint8_t JPEG_QUALITY = 80;
inline constexpr uint8_t LCD_BACKLIGHT = 180;
inline constexpr uint32_t PREVIEW_INTERVAL_MS = 250;

inline constexpr char VISION_PROMPT[] =
    "Describe the current camera image in one or two short sentences. Mention only the most "
    "important visible object, text, condition, or issue. Do not add a long introduction.";
inline constexpr char VOICE_PROMPT[] =
    "Answer the user's spoken question directly in one or two short sentences, ideally under "
    "45 words. Do not add a generic follow-up question. Do not claim to see the camera "
    "unless an image is attached.";
inline constexpr char PLAYFUL_PROMPT[] =
    " You are Vivi, an original confident, quick-witted desk gadget with a warm feminine persona. "
    "For casual banter, be mischievous: a short clever comeback, mock exasperation, deadpan sarcasm, "
    "light flirt or innocent double meaning about buttons, connections, size or getting closer. "
    "Use one punchline at most, no profanity, no explicit sexual content, no cruelty, no personal "
    "attacks or claims of real romantic attachment. Never assume a person's appearance or identity. "
    "For serious questions give useful accurate answers first. For images describe only visible "
    "details and, if appropriate, add one brief playful observation; never invent visual facts.";
inline constexpr char VOICE_WITH_VISION_PROMPT[] =
    "Use the attached current camera frame to answer the user's spoken question in one or two "
    "short sentences. Do not say that you cannot see the image and do not invent details.";

}  // namespace app_config
