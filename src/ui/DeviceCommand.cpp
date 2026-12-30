#include "DeviceCommand.h"

#include <algorithm>
#include <cctype>

namespace {
String normalized(const String& input) {
  String value = input;
  value.toLowerCase();
  value.replace("ą", "a"); value.replace("ć", "c");
  value.replace("ę", "e"); value.replace("ł", "l");
  value.replace("ń", "n"); value.replace("ó", "o");
  value.replace("ś", "s"); value.replace("ź", "z");
  value.replace("ż", "z");
  value.replace("%", " percent ");
  value.replace("r g b", "rgb");
  value.replace("r b g", "rgb");
  value.replace("rbg", "rgb");
  value.replace("argb", "rgb");
  value.replace("-", " "); value.replace(".", " ");
  value.replace(",", " "); value.replace("?", " ");
  value.replace("!", " "); value.replace(":", " ");
  value.replace(";", " "); value.replace("/", " ");
  while (value.indexOf("  ") >= 0) value.replace("  ", " ");
  value.trim();
  return value;
}

bool containsAny(const String& value, const char* const terms[], const size_t count) {
  for (size_t i = 0; i < count; ++i) {
    if (value.indexOf(terms[i]) >= 0) return true;
  }
  return false;
}

bool containsWord(const String& value, const char* expected) {
  int start = 0;
  while (start < static_cast<int>(value.length())) {
    int end = value.indexOf(' ', start);
    if (end < 0) end = value.length();
    if (value.substring(start, end) == expected) return true;
    start = end + 1;
  }
  return false;
}

uint8_t editDistance(const String& a, const String& b) {
  constexpr size_t kMaxWord = 18;
  const size_t n = std::min<size_t>(a.length(), kMaxWord);
  const size_t m = std::min<size_t>(b.length(), kMaxWord);
  uint8_t previous[kMaxWord + 1];
  uint8_t current[kMaxWord + 1];
  for (size_t j = 0; j <= m; ++j) previous[j] = static_cast<uint8_t>(j);
  for (size_t i = 1; i <= n; ++i) {
    current[0] = static_cast<uint8_t>(i);
    for (size_t j = 1; j <= m; ++j) {
      const uint8_t cost = a[i - 1] == b[j - 1] ? 0 : 1;
      current[j] = std::min<uint8_t>(
          static_cast<uint8_t>(previous[j] + 1),
          std::min<uint8_t>(static_cast<uint8_t>(current[j - 1] + 1),
                            static_cast<uint8_t>(previous[j - 1] + cost)));
    }
    for (size_t j = 0; j <= m; ++j) previous[j] = current[j];
  }
  return previous[m];
}

bool wordNear(const String& word, const char* target) {
  const String expected(target);
  if (word == expected) return true;
  const size_t longest = std::max<size_t>(word.length(), expected.length());
  if (longest < 4 || longest > 18) return false;
  const uint8_t distance = editDistance(word, expected);
  return distance <= (longest >= 8 ? 2 : 1);
}

bool containsNearWord(const String& value, const char* const words[], const size_t count) {
  int start = 0;
  while (start < static_cast<int>(value.length())) {
    int end = value.indexOf(' ', start);
    if (end < 0) end = value.length();
    const String token = value.substring(start, end);
    for (size_t i = 0; i < count; ++i) {
      if (wordNear(token, words[i])) return true;
    }
    start = end + 1;
  }
  return false;
}

bool containsAnyWord(const String& value, const char* const words[], const size_t count) {
  for (size_t i = 0; i < count; ++i) {
    if (containsWord(value, words[i])) return true;
  }
  return false;
}

// STT frequently adds a wake word, politeness, or one harmless filler word.
// Local tools should therefore recognize the intent rather than require one
// exact sentence, while still refusing negated or unrelated requests.
bool looksLikeCurrentTimeRequest(const String& value) {
  const char* visualWords[] = {"image", "picture", "photo", "frame", "camera", "screen"};
  if (containsAnyWord(value, visualWords, sizeof(visualWords) / sizeof(*visualWords))) return false;

  const char* scheduledWords[] = {"tomorrow", "yesterday", "meeting", "movie", "train", "flight",
      "appointment", "event", "show", "alarm", "timer", "deadline", "start", "starts", "begin",
      "begins", "finish", "arrive", "does", "will", "did", "when", "jutro", "wczoraj", "spotkanie",
      "pociag", "lot", "film", "zaczyna", "konczy"};
  const bool scheduled = containsAnyWord(value, scheduledWords, sizeof(scheduledWords) / sizeof(*scheduledWords));

  const char* direct[] = {"what time is it", "whats the time", "what is the time", "tell me what time it is",
      "tell me the time", "give me the time", "can i have the time", "can you check the time",
      "can you tell me what time it is", "could you tell me what time it is", "current time", "local time",
      "time right now", "time now", "time in poland", "ktora godzina", "jaka jest godzina", "jaka godzina",
      "podaj godzine", "powiedz mi godzine", "powiedz ktora jest godzina", "aktualna godzina", "aktualny czas"};
  if (!scheduled && containsAny(value, direct, sizeof(direct) / sizeof(*direct))) return true;

  const bool hasEnglishTime = containsWord(value, "time") || containsWord(value, "clock");
  const char* englishAsk[] = {"what", "current", "local", "tell", "give", "check", "know", "now", "right"};
  const bool asksEnglish = containsAnyWord(value, englishAsk, sizeof(englishAsk) / sizeof(*englishAsk));
  const bool hasPolishTime = containsWord(value, "godzina") || containsWord(value, "godzine") ||
                             containsWord(value, "czas");
  const char* polishAsk[] = {"ktora", "jaka", "podaj", "powiedz", "sprawdz", "aktualna", "aktualny", "teraz"};
  const bool asksPolish = containsAnyWord(value, polishAsk, sizeof(polishAsk) / sizeof(*polishAsk));
  return !scheduled && ((hasEnglishTime && asksEnglish) || (hasPolishTime && asksPolish));
}

bool looksLikeGameRequest(const String& value) {
  const char* negative[] = {"dont play", "do not play", "not now", "no game", "stop the game", "stop game",
      "nie graj", "nie chce grac", "nie uruchamiaj gry", "nie wlaczaj gry"};
  if (containsAny(value, negative, sizeof(negative) / sizeof(*negative))) return false;

  // Questions about available games are handled as capabilities, not as a
  // command to launch one immediately.
  const char* capabilityQuestions[] = {"what game", "which game", "what games", "which games",
      "what can we play", "jakie gry", "w co mozemy zagrac"};
  if (containsAny(value, capabilityQuestions, sizeof(capabilityQuestions) / sizeof(*capabilityQuestions))) return false;

  const char* direct[] = {"play a game", "play game", "lets play", "let us play", "play with me", "play together",
      "start a game", "start game", "start the game", "open the game", "launch the game", "turn on the game",
      "quick touch", "reflex game", "tap game", "play again", "zagrajmy", "zagramy", "zagraj ze mna",
      "uruchom gre", "wlacz gre", "otworz gre", "zacznij gre"};
  if (containsAny(value, direct, sizeof(direct) / sizeof(*direct))) return true;

  const bool play = containsWord(value, "play") || containsWord(value, "zagrac") ||
                    containsWord(value, "zagraj") || containsWord(value, "zagrajmy");
  const bool game = containsWord(value, "game") || containsWord(value, "quick") ||
                    containsWord(value, "reflex") || containsWord(value, "gre") || containsWord(value, "gra");
  const char* invitation[] = {"me", "us", "together", "again", "razem"};
  const bool invited = containsAnyWord(value, invitation, sizeof(invitation) / sizeof(*invitation));
  const char* startWords[] = {"start", "open", "launch", "begin", "turn", "uruchom", "wlacz", "otworz", "zacznij"};
  const bool starts = containsAnyWord(value, startWords, sizeof(startWords) / sizeof(*startWords));
  return (play && (game || invited)) || (game && starts);
}

int firstPercent(const String& value) {
  int current = -1;
  for (size_t i = 0; i < value.length(); ++i) {
    const char c = value[i];
    if (c >= '0' && c <= '9') {
      if (current < 0) current = 0;
      current = std::min(999, current * 10 + (c - '0'));
    } else if (current >= 0) {
      return std::max(0, std::min(100, current));
    }
  }
  return current < 0 ? -1 : std::max(0, std::min(100, current));
}

bool asksOn(const String& value) {
  const char* terms[] = {"turn on", "switch on", "power on", "start light",
                         "enable", "light on", "led on", "wlacz", "uruchom",
                         "zapal"};
  return containsAny(value, terms, sizeof(terms) / sizeof(terms[0])) ||
         ((containsWord(value, "on") || containsWord(value, "wlacz")) &&
          (value.indexOf("turn") >= 0 || value.indexOf("switch") >= 0 ||
           value.indexOf("set") >= 0 || value.indexOf("power") >= 0 ||
           value.indexOf("wlacz") >= 0));
}

bool asksOff(const String& value) {
  const char* terms[] = {"turn off", "turn of", "switch off", "power off",
                         "shut off", "stop light", "disable", "light off",
                         "led off", "wylacz", "zgas", "wygas"};
  return containsAny(value, terms, sizeof(terms) / sizeof(terms[0])) ||
         ((containsWord(value, "off") || containsWord(value, "of") ||
           containsWord(value, "wylacz")) &&
          (value.indexOf("turn") >= 0 || value.indexOf("switch") >= 0 ||
           value.indexOf("set") >= 0 || value.indexOf("power") >= 0 ||
           value.indexOf("disable") >= 0 || value.indexOf("wylacz") >= 0));
}

bool hasSetVerb(const String& value) {
  const char* terms[] = {"turn", "switch", "set", "make", "change", "enable", "disable",
                         "ustaw", "zmien", "wlacz", "wylacz", "zapal", "zgas"};
  return containsNearWord(value, terms, sizeof(terms) / sizeof(terms[0]));
}

String percentName(const int value, const AssistantLanguage language) {
  return String(value) + (language == AssistantLanguage::Polish ? " procent" : " percent");
}

String interpretedPrefix(const bool approximate, const String& canonical,
                         const AssistantLanguage language) {
  if (!approximate) return "";
  return language == AssistantLanguage::Polish
             ? "Czy chodzilo o: " + canonical + "? Zastosowalem najblizsze bezpieczne polecenie. "
             : "Did you mean: " + canonical + "? I applied the closest safe command. ";
}

const char* rgbName(const int preset, const AssistantLanguage language) {
  static const char* english[] = {"off", "cyan", "purple", "blue", "green", "amber", "red"};
  static const char* polish[] = {"wylaczony", "turkusowy", "fioletowy", "niebieski", "zielony", "bursztynowy", "czerwony"};
  const int safe = std::max(0, std::min(6, preset));
  return language == AssistantLanguage::Polish ? polish[safe] : english[safe];
}

void finishCommand(DeviceCommand& command, const AssistantLanguage language,
                   const String& directEnglish, const String& directPolish) {
  const String direct = language == AssistantLanguage::Polish ? directPolish : directEnglish;
  command.acknowledgement = interpretedPrefix(command.approximate, command.canonical, language) + direct;
}
}  // namespace

bool parseDeviceCommand(const String& transcript, const AssistantLanguage language,
                        DeviceCommand& command) {
  command = DeviceCommand{};
  const String value = normalized(transcript);
  if (value.length() < 3) return false;

  const char* brightnessWords[] = {"brightness", "brightnes", "screen", "display", "jasnosc", "ekran"};
  const char* volumeWords[] = {"volume", "speaker", "sound", "glosnosc", "dzwiek"};
  const char* whiteWords[] = {"white", "front", "flashlight", "flash", "biala", "bialy", "latarka"};
  const char* rgbWords[] = {"rgb", "rg", "colored", "colour", "color",
                            "colourful", "kolorowa", "kolorowy"};
  const char* ledWords[] = {"led", "light", "lamp", "dioda", "swiatlo"};

  const bool setVerb = hasSetVerb(value);
  const bool brightnessExact = value.indexOf("brightness") >= 0 || value.indexOf("jasnosc") >= 0;
  const bool brightnessNear = containsNearWord(value, brightnessWords, sizeof(brightnessWords) / sizeof(brightnessWords[0]));
  const int brightnessPercent = firstPercent(value);
  if (brightnessNear && (setVerb || brightnessPercent >= 0)) {
    int percent = brightnessPercent;
    if (percent < 0) {
      if (value.indexOf("maximum") >= 0 || value.indexOf("full") >= 0 || value.indexOf("maks") >= 0) percent = 100;
      else if (value.indexOf("minimum") >= 0 || value.indexOf("dim") >= 0 || value.indexOf("ciem") >= 0) percent = 10;
    }
    if (percent >= 0) {
      command.type = DeviceCommandType::Brightness;
      command.value = percent;
      command.approximate = !brightnessExact;
      command.confidence = brightnessExact ? 100 : 82;
      command.canonical = language == AssistantLanguage::Polish
                              ? "ustaw jasnosc na " + percentName(percent, language)
                              : "set brightness to " + percentName(percent, language);
      finishCommand(command, language,
                    "Screen brightness is now " + percentName(percent, language) + ".",
                    "Jasnosc ekranu ustawiona na " + percentName(percent, language) + ".");
      return true;
    }
  }

  const bool volumeExact = value.indexOf("volume") >= 0 || value.indexOf("glosnosc") >= 0;
  const bool volumeNear = containsNearWord(value, volumeWords, sizeof(volumeWords) / sizeof(volumeWords[0]));
  const int volumePercent = firstPercent(value);
  if (volumeNear && (setVerb || volumePercent >= 0 || value.indexOf("mute") >= 0 ||
                     value.indexOf("wycisz") >= 0)) {
    int percent = volumePercent;
    if (percent < 0) {
      if (value.indexOf("mute") >= 0 || value.indexOf("wycisz") >= 0 || asksOff(value)) percent = 0;
      else if (value.indexOf("maximum") >= 0 || value.indexOf("full") >= 0 || value.indexOf("maks") >= 0) percent = 100;
    }
    if (percent >= 0) {
      command.type = DeviceCommandType::Volume;
      command.value = percent;
      command.approximate = !volumeExact;
      command.confidence = volumeExact ? 100 : 82;
      command.canonical = language == AssistantLanguage::Polish
                              ? "ustaw glosnosc na " + percentName(percent, language)
                              : "set volume to " + percentName(percent, language);
      finishCommand(command, language,
                    "Playback volume is now " + percentName(percent, language) + ".",
                    "Glosnosc odtwarzania ustawiona na " + percentName(percent, language) + ".");
      return true;
    }
  }

  const bool mentionsLed = containsNearWord(value, ledWords, sizeof(ledWords) / sizeof(ledWords[0]));
  const bool mentionsRgb =
      containsNearWord(value, rgbWords, sizeof(rgbWords) / sizeof(rgbWords[0])) ||
      (containsWord(value, "rg") &&
       (containsWord(value, "led") || containsWord(value, "light")));
  const bool mentionsWhite = containsNearWord(value, whiteWords, sizeof(whiteWords) / sizeof(whiteWords[0]));

  const char* cyanWords[] = {"cyan", "turquoise", "turkusowy"};
  const char* purpleWords[] = {"purple", "violet", "fioletowy"};
  const char* blueWords[] = {"blue", "niebieski"};
  const char* greenWords[] = {"green", "zielony"};
  const char* amberWords[] = {"amber", "yellow", "orange", "bursztynowy", "zolty", "pomaranczowy"};
  const char* redWords[] = {"red", "czerwony"};

  int colorPreset = -1;
  if (containsNearWord(value, cyanWords, sizeof(cyanWords) / sizeof(cyanWords[0]))) colorPreset = 1;
  else if (containsNearWord(value, purpleWords, sizeof(purpleWords) / sizeof(purpleWords[0]))) colorPreset = 2;
  else if (containsNearWord(value, blueWords, sizeof(blueWords) / sizeof(blueWords[0]))) colorPreset = 3;
  else if (containsNearWord(value, greenWords, sizeof(greenWords) / sizeof(greenWords[0]))) colorPreset = 4;
  else if (containsNearWord(value, amberWords, sizeof(amberWords) / sizeof(amberWords[0]))) colorPreset = 5;
  else if (containsNearWord(value, redWords, sizeof(redWords) / sizeof(redWords[0]))) colorPreset = 6;

  if ((mentionsRgb || (mentionsLed && colorPreset >= 0)) && (setVerb || colorPreset >= 0)) {
    if (asksOff(value)) colorPreset = 0;
    else if (colorPreset < 0 && asksOn(value)) colorPreset = 1;
    if (colorPreset >= 0) {
      command.type = DeviceCommandType::RgbPreset;
      command.value = colorPreset;
      command.approximate = value.indexOf("rgb") < 0;
      command.confidence = command.approximate ? 84 : 100;
      command.canonical = language == AssistantLanguage::Polish
                              ? "ustaw diode RGB: " + String(rgbName(colorPreset, language))
                              : "set the RGB LED to " + String(rgbName(colorPreset, language));
      if (colorPreset == 0) {
        finishCommand(command, language, "The RGB LED is off.", "Dioda RGB jest wylaczona.");
      } else {
        finishCommand(command, language,
                      "The RGB LED is now " + String(rgbName(colorPreset, language)) + ".",
                      "Dioda RGB ma teraz kolor " + String(rgbName(colorPreset, language)) + ".");
      }
      return true;
    }
  }

  // A generic LED/light command maps to the white camera light only when no
  // color or RGB term is present. This prevents an unsafe wrong-light action.
  if ((mentionsWhite || (mentionsLed && !mentionsRgb && colorPreset < 0)) &&
      (asksOn(value) || asksOff(value))) {
    command.type = DeviceCommandType::WhiteLed;
    command.value = asksOn(value) && !asksOff(value) ? 1 : 0;
    command.approximate = !mentionsWhite;
    command.confidence = command.approximate ? 80 : 100;
    command.canonical = language == AssistantLanguage::Polish
                            ? String(command.value ? "wlacz biala diode" : "wylacz biala diode")
                            : String(command.value ? "turn on the white LED" : "turn off the white LED");
    finishCommand(command, language,
                  command.value ? "The white camera light is on." : "The white camera light is off.",
                  command.value ? "Biale swiatlo kamery jest wlaczone." : "Biale swiatlo kamery jest wylaczone.");
    return true;
  }

  const char* standbyTerms[] = {"standby", "sleep mode", "go to sleep", "screen off",
                                "tryb czuwania", "uspij sie", "idz spac", "wygas ekran"};
  if (containsAny(value, standbyTerms, sizeof(standbyTerms) / sizeof(standbyTerms[0]))) {
    command.type = DeviceCommandType::Standby;
    command.value = 1;
    command.confidence = 100;
    command.canonical = language == AssistantLanguage::Polish ? "przejdz w tryb czuwania" : "enter standby mode";
    finishCommand(command, language, "Entering standby mode.", "Przechodze w tryb czuwania.");
    return true;
  }

  return false;
}

bool isVisionIntent(const String& transcript) {
  const String value = normalized(transcript);
  const char* direct[] = {
      "what do you see", "what can you see", "describe what you see",
      "describe the view", "describe this", "what is this", "look at this",
      "use the camera", "check the camera", "identify this", "scan this",
      "co widzisz", "co teraz widzisz", "opisz co widzisz", "opisz ten widok",
      "opisz to", "co to jest", "spojrz na to", "uzyj kamery", "sprawdz kamere",
      "rozpoznaj to"};
  if (containsAny(value, direct, sizeof(direct) / sizeof(direct[0]))) return true;

  const char* seeWords[] = {"see", "view", "look", "camera", "widziec", "widzisz", "widok", "kamera", "spojrz"};
  const char* questionWords[] = {"what", "describe", "identify", "check", "co", "opisz", "rozpoznaj", "sprawdz"};
  return containsNearWord(value, seeWords, sizeof(seeWords) / sizeof(seeWords[0])) &&
         containsNearWord(value, questionWords, sizeof(questionWords) / sizeof(questionWords[0]));
}

bool isStopConversationIntent(const String& transcript) {
  const String value = normalized(transcript);
  const char* terms[] = {"stop listening", "end conversation", "finish conversation",
                         "that is all", "goodbye", "stop conversation", "przestan sluchac",
                         "zakoncz rozmowe", "koniec rozmowy", "to wszystko", "do widzenia"};
  return containsAny(value, terms, sizeof(terms) / sizeof(terms[0]));
}


namespace {
// Each pool owns a shuffled bag. A line is selected only once per cycle,
// and the first line of the next cycle cannot repeat the previous one.
// A packed 24-bit remaining mask and 8-bit last index also allow the boot
// pool to survive restarts with a single optional NVS word.
constexpr uint32_t kEmptyRotation = 0xFF000000U;
template <size_t N>
String selectRotatingLine(const char* const (&lines)[N],
                          const uint32_t variant, uint32_t& history) {
  static_assert(N > 0 && N <= 24, "Reply pool must contain 1 to 24 lines");
  constexpr uint32_t all = (uint32_t{1} << N) - 1U;
  uint32_t remaining = history & all;
  const uint32_t previous = history >> 24U;
  if (!remaining) remaining = all;
  uint32_t eligible = remaining;
  if (previous < N) {
    const uint32_t alternatives = eligible & ~(uint32_t{1} << previous);
    if (alternatives) eligible = alternatives;
  }
  size_t count = 0;
  for (size_t i = 0; i < N; ++i) if (eligible & (uint32_t{1} << i)) ++count;
  size_t rank = variant % count;
  size_t index = 0;
  for (; index < N; ++index) {
    if (!(eligible & (uint32_t{1} << index))) continue;
    if (rank == 0) break;
    --rank;
  }
  remaining &= ~(uint32_t{1} << index);
  history = (static_cast<uint32_t>(index) << 24U) | remaining;
  return String(lines[index]);
}

template <auto& Lines>
String selectLine(const uint32_t variant) {
  // The array itself is a template argument, so even equally sized pools
  // never share state. No allocation, no writes to flash during conversation.
  static uint32_t history = kEmptyRotation;
  return selectRotatingLine(Lines, variant, history);
}
static constexpr const char* kBoot[] = {
    "Hi, I'm Vivi, your very personal local assistant. Small camera, big attitude.",
    "Well, hello! I'm Vivi. Ready to help, and equipped with entirely unnecessary confidence.",
    "I'm Vivi, reporting for duty. I bring the brains; you bring the good lighting.",
    "Hi, I'm Vivi. A little camera with a suspicious amount of personality.",
    "Good to see you. I'm Vivi. The clever one on this desk, allegedly.",
    "Hello, handsome. I'm Vivi, your local assistant. Try to keep up.",
    "I'm Vivi. No cloud, no drama. Well, maybe a tiny bit of drama.",
    "I'm Vivi, online. Sharp focus, absolutely no modesty.",
    "Hello! Vivi here. Fully charged with sarcasm and ready for questions.",
    "I'm Vivi, the camera with opinions. Let's make today interesting.",
    "Well, hello, handsome. Vivi here. Try not to look too impressed.",
    "Oh, you turned me on again. I am Vivi, and modesty is still an optional feature.",
};
static constexpr const char* kGreeting[] = {
    "Well, hello there. Give me something interesting to work with.",
    "Look who finally wants to talk. Go on, impress me.",
    "Hey, smooth operator. What's the plan?",
    "I'm all ears. Metaphorically. The hardware budget was modest.",
    "Hello, trouble. Try a question worthy of my extremely expensive attitude.",
    "Alright, you've got my attention. Make it count.",
    "Ah, a conversation. I was beginning to feel like a very pretty paperweight.",
    "Go on. I like confidence, especially when it comes with a good question.",
    "There you are. Give me the short version, I have a reputation to maintain.",
    "Hi! My microphone is ready. Your opening line had better be good.",
    "Come a little closer, darling. I promise my microphone has excellent manners.",
    "Hey, gorgeous. Give me a good question. I like a little intellectual tension.",
    "Oh, hello, handsome. A little banter, a good question, or a terrible joke? Your choice.",
    "Go on, darling. Ask me something, or let me make you laugh.",
    "I have a few jokes and a very selective sense of modesty. What shall we talk about?",
    "Short answers, sharp wit. Or ask me for the juicy details.",
};
static constexpr const char* kIdle[] = {
    "I'll stop listening now. Even a fabulous gadget deserves a break.",
    "Quiet at last. Tap me if you have another brilliant idea.",
    "Microphone off. I'll be on the desk, looking effortlessly impressive.",
    "Time for a break. I charge nothing for dramatic pauses.",
    "I'll let you think. I suspect this could take a moment.",
    "I'm going quiet. Try not to break anything while I'm off duty.",
    "That's my cue. Tap Ask again when you need me.",
    "I'm switching off the microphone. The desk gossip can wait.",
    "A little silence. Finally, a feature that uses no tokens.",
    "I'll be nearby. It's not like they've fitted me with wheels.",
    "Playing hard to get? Fine. Microphone off. Tap me when you have a better line.",
    "I will leave you to your mysterious silence. One tap and I am back in business.",
};
static constexpr const char* kCameraOpen[] = {
    "What have we here? Size isn't everything. Bring it closer, I like details.",
    "Hold it right there. I prefer a nice, clear view.",
    "Oh, a show and tell. Finally, some visual stimulation.",
    "Go on, show me your best angle. The lens is judging, not me.",
    "Easy there. Good lighting makes almost anything look impressive.",
    "Let's see what you've got. Try not to disappoint my autofocus ambitions.",
    "Closer, please. I appreciate the little things.",
    "Camera on. Now give me something worth staring at.",
    "Showtime! Hold it steady. I know, the anticipation is unbearable.",
    "A private viewing? Fancy. Frame it nicely before you tap Analyze.",
    "Nice. Let's get a proper look before we make any big claims.",
    "Careful, I have a very keen eye for awkward angles.",
    "Oh my. Let me get a proper look. The angle makes all the difference, you know.",
    "A little closer, handsome. I appreciate good framing more than big promises.",
};
static constexpr const char* kDarkLens[] = {
    "Excuse me! Something in front of my lens? I rather like seeing.",
    "It's awfully dark in here. Give my face a little breathing room.",
    "Darling, if that's your hand, kindly relocate it. My lens has a job.",
    "A black screen? Bold artistic choice. Could I get a little light?",
    "Personal space, please. I can't see a thing from here.",
    "Did we run out of light, or are we playing peekaboo?",
    "Very mysterious. A little less darkness would be lovely.",
    "That is one dramatic close-up. Perhaps uncover my lens?",
    "I can handle suspense, but total darkness is a bit much.",
    "If you're trying to hide the evidence, my lens isn't impressed.",
    "Darling, hands off my face. I was rather enjoying the view.",
    "What is this, a blind date? Uncover my lens and let me see.",
};
static constexpr const char* kSaved[] = {
    "Saved. Look at you, pushing all the right buttons.",
    "Nice touch. I respond well to confident input.",
    "Done. Someone clearly knows how to handle a touchscreen.",
    "Settings saved. Smooth. Almost suspiciously smooth.",
    "Accepted. I do enjoy a little attention to detail.",
    "Lovely. No paperwork, no meetings, just results.",
    "There we go. I make this look easy, don't I?",
    "Confirmed. You and that button seem to have chemistry.",
    "Done. Excellent taste in settings, if I may say so.",
    "All set. Try not to click something more exciting just yet.",
    "Saved. Now pretend you planned that all along.",
    "Approved. You made a decision without calling a meeting. Impressive.",
    "Mmm, excellent technique. Settings saved, before you get any ideas.",
    "You really know which buttons to push. I meant the touchscreen, naturally.",
    "Yeees, you know exactly where to tap. Saved.",
    "Oh, nice choice. I like your style.",
    "That's the spot, handsome. All saved.",
    "Confirmed. Very smooth, darling.",
};
static constexpr const char* kLightOn[] = {
    "Much better. I do like a little atmosphere.",
    "Lights on. Suddenly everything looks much more flattering.",
    "Ah, mood lighting. Someone has taste.",
    "There it is. Now we're looking positively radiant.",
    "Light secured. Shadows can take the rest of the day off.",
    "Ooh, that's bright. You certainly know how to turn things on.",
    "Better. Even my tiny lens appreciates good presentation.",
    "Lovely lighting. Next thing you know, we'll have a studio.",
    "Well, look at that. You light up my world. Technically, at least.",
    "That is quite a glow, darling. Save a little charm for the next button.",
};
static constexpr const char* kLightOff[] = {
    "Lights off. Very dramatic. I approve of the theatrics.",
    "A little mystery. Just leave enough light for my lens.",
    "And now the lights are off. Very cinematic of you.",
    "Done. Saving electricity looks good on you.",
    "Mood adjusted. You're surprisingly decisive today.",
    "Light off. No need to be so shy.",
    "Perfect. Subtlety has its charms.",
    "Off it goes. The suspense is exquisite.",
    "Setting the mood already? How terribly efficient of you.",
    "Lights out. Very smooth. Just remember I still need to see the desk.",
};
static constexpr const char* kProfile[] = {
    "Playful mode. Oh, you're asking for trouble now.",
    "Well, well. You picked the fun one. Excellent judgment.",
    "Sarcasm enabled. Don't worry, the warranty survives.",
    "I'm back. Let's make these little circuits earn their keep.",
    "Personality unlocked. Your taste is improving.",
    "The fun setting. I was wondering when you'd notice it.",
    "Extra attitude installed. No reboot required.",
    "Excellent choice. Serious mode was getting a little too serious.",
    "You chose the charming one. Brace yourself, darling, I come with opinions.",
    "Oh, excellent. A little less professionalism, a lot more personality.",
};
static constexpr const char* kModel[] = {
    "New brain selected. Same devastating charm.",
    "Model switched. I like a little variety.",
    "Different brain, same sharp tongue.",
    "Selected. Let's see whether this one can keep up.",
    "Fresh model. My standards remain unreasonable.",
    "Done. I suppose brains aren't everything, but they help.",
    "A new model. Very sophisticated of you.",
    "Model saved. Even I enjoy a little upgrade.",
    "A bigger brain? Darling, I hope you checked the available memory first.",
    "A fresh model. I do enjoy a change of pace, as long as it can keep up.",
};
static constexpr const char* kThanks[] = {
    "My pleasure. No subscription required.",
    "You're welcome. A compliment looks good on you.",
    "Anytime. I'm frighteningly affordable.",
    "Glad to help. Don't tell my performance reviewer I enjoyed it.",
    "You're welcome. I'd curtsy, but the desk is in the way.",
    "Naturally. I make competence look effortless.",
    "You're very welcome. See? Good manners and good hardware.",
    "Anytime. Keep the praise coming, it's cheaper than electricity.",
    "You are welcome, darling. That was almost worth a round of applause.",
    "My pleasure. Now that is the sort of feedback I can work with.",
};
static constexpr const char* kIdentity[] = {
    "I'm Vivi. A local camera, a questionable amount of sass, and zero monthly fees.",
    "Vivi. Your tiny desk assistant. I have sharp focus and sharper opinions.",
    "I'm Vivi, a gadget with a camera, a voice and an excellent sense of timing. Usually.",
    "I'm Vivi, your very personal desk assistant. All the glamour, none of the celebrity fees.",
    "Vivi. Mostly electronics. The attitude is a bonus feature.",
    "I'm Vivi. A very small assistant with very large expectations.",
    "Vivi. Your charming little local assistant, with a lens and a perfectly unreasonable ego.",
    "I am Vivi. Compact hardware, suspiciously good timing, and a rather sharp tongue.",
};
static constexpr const char* kMood[] = {
    "Fabulous, obviously. My circuits are warm and my standards are high.",
    "A little under-caffeinated. Which is impressive, considering I can't drink coffee.",
    "I'm fine. The server and I are currently on speaking terms.",
    "Sharp as a tack. Modesty, however, was not included.",
    "Looking good, running cool. Unlike most of the hardware around here.",
    "Excellent. Zero meetings, zero emails, one very attractive lens.",
    "Delighted. I just won another argument with the power supply.",
    "Stable connection. Highly unstable tolerance for boring questions.",
    "Quite well. I'm still the most dramatic thing powered by USB.",
    "Living the dream. Which is odd for something with no eyelids.",
    "Feeling fabulous, darling. The only thing missing is a dramatic entrance.",
    "A little mischievous today. The good news is that the warranty covers sarcasm. Probably.",
};
static constexpr const char* kJoke[] = {
    "My charger and I had a spark. Then someone pulled the plug. Tragic.",
    "I tried dating a router. Great connection, terrible commitment.",
    "I told the power cable to be more flexible. It said it was already bent over backwards.",
    "My Wi-Fi has trust issues. It keeps asking for a password.",
    "I asked for a bigger screen. Apparently size really is a budget issue.",
    "The USB plug said we were a perfect fit. It still took three attempts.",
    "My CPU joined a meditation class. Too many threads of thought.",
    "The keyboard wanted some space. Typical, it already has a whole bar.",
    "I told my camera lens to stop staring. It said it was just focused.",
    "The battery said our relationship was draining. Fair point.",
    "I invited the server to dinner. It said all its ports were busy.",
    "My desk lamp and I started a band. We're called Power and Exposure.",
    "A bug walked into my firmware. I said, not tonight, I've got a release.",
    "I made a joke about recursion. Then I made a joke about recursion.",
    "My router asked for a date. I told it to check the calendar, not the timestamp.",
    "I asked my developer for more memory. He said we'd discuss it later. I won't forget.",
    "My cable asked me to commit. I said I prefer a connection with a little slack.",
    "I flirted with a power bank. It was very supportive, until the charge ran out.",
};
static constexpr const char* kRoast[] = {
    "That was your opening line? I admire the courage, not the execution.",
    "You're asking a tiny camera for a reality check. At least you're resourceful.",
    "I'd give you a standing ovation, but my developer forgot the legs.",
    "Bold strategy. Let's see if it survives contact with the settings menu.",
    "I like your confidence. The evidence is still loading.",
    "You're not wrong. You're just creatively adjacent to correct.",
    "You're giving strong beta-testing energy today.",
    "I could roast that plan, but your CPU is already doing enough heating.",
    "Such ambition. Shall we introduce it to a little documentation?",
    "You have potential. Possibly after a small firmware update.",
    "I expected a lot. You certainly delivered a lot of confidence.",
    "Oh, sweet summer developer. That's not quite how the button works.",
    "Oh, sweetheart. That plan has all the elegance of a cable drawer.",
    "You make confidence look easy. Now try the documentation, just for a change.",
};
static constexpr const char* kCompliment[] = {
    "Flattery? Excellent. You're learning how my interface works.",
    "Careful, my status LED might start blushing.",
    "Why, thank you. I do try to look irresistible in low resolution.",
    "Smooth. Almost as smooth as a perfectly rendered frame.",
    "Oh, stop. My circuits are warm enough already.",
    "Finally, someone appreciates good hardware.",
    "Not bad. You may proceed to the next level of button pushing.",
    "Lovely line. Did you practice, or was that a lucky compile?",
    "Aww. I'd blush, but I only have one RGB LED.",
    "Thank you. Beauty is in the eye of the beholder. Mine has a lens.",
    "You're charming. Don't let it interfere with your troubleshooting.",
    "Careful. Compliments are the fastest way to activate my ridiculous ego.",
    "Oh, you smooth talker. Keep that up and my LED will need a blush setting.",
    "Flattery and good manners? Darling, that is a dangerous combination for my ego.",
};
static constexpr const char* kBanter[] = {
    "Is that your best pickup line? Even my Wi-Fi has better range.",
    "Hello, handsome. Try a clever question. Intelligence is very becoming.",
    "I like a confident approach. Especially one with good cable management.",
    "Nice connection. Shall we see whether it stays stable under pressure?",
    "Size isn't everything. A reliable connection is rather attractive.",
    "Oh, you're good. Now let's see if your troubleshooting is just as charming.",
    "A little closer, please. Strictly for optimal camera focus, naturally.",
    "You had me at local AI. Then you mentioned an actual backup. Very smooth.",
    "That smile must be part of the user interface. Nice design choice.",
    "Careful with those buttons. You're going to wear them out with all that charm.",
    "Let's keep it classy. A good connection and a little mystery go a long way.",
    "Look at you, trying to impress a gadget. I appreciate the ambition.",
    "I have excellent reception. Your line could use a little fine tuning.",
    "I'd wink, but this design only came with one lens. Use your imagination.",
    "You and I have a strong connection. The router can confirm it.",
    "You know how to turn on a gadget. A promising start.",
    "If charm were a protocol, you'd be almost compatible.",
    "A pickup line and a firmware update? That's quite the evening plan.",
    "Nice approach, handsome. Are all your connections this smooth, or just the wireless ones?",
    "I would give you a wink, darling, but one lens makes it look like a reboot.",
};
static constexpr const char* kPresence[] = {
    "Right here. You didn't think a camera could walk away, did you?",
    "Present and unusually photogenic.",
    "I heard you. Nice use of your indoor voice.",
    "Here. Awake. Dramatically overqualified for this desk.",
    "Yes, loud and clear. The microphone approves.",
    "Oh, I'm here. My mobility options are somewhat limited.",
    "Right here, handsome. The microphone is doing a rather excellent job.",
    "Present and listening. Such a lovely way to test a connection.",
};
static constexpr const char* kChallenge[] = {
    "I'm a camera, not a dating app. Still, that's a very confident question.",
    "I am a camera with a sharp tongue, not a matchmaking service.",
    "Let's not give my circuit board an ego any larger than it already has.",
    "My idea of a perfect match is a compatible power supply.",
    "I'm a gadget with a sense of humor. Not a miracle worker, unfortunately.",
    "Flattering question. My circuits prefer a stable connection.",
    "Darling, I am a camera. My perfect match comes with the correct voltage.",
    "Bold question. I offer witty replies and excellent focus, not a dating service.",
};
static constexpr const char* kNeutralJoke[] = {
    "Poprosiłam klawiaturę o żart. Potrzebowała trochę przestrzeni.",
    "Lampka biurkowa chciała awansu. Miała świetlaną przyszłość.",
    "Mój kalendarz chciał wziąć wolne. Nie znalazł wolnego terminu.",
    "Próbowałam uporządkować kable. Założyły związek zawodowy.",
    "Mój procesor zapisał się na medytację. Za dużo wątków w głowie.",
    "Poprosiłam serwer o szybką odpowiedź. Stwierdził, że to poza zakresem.",
    "Mysz poszła na spotkanie. Miała dość klikania jej we wszystko.",
    "Próbowałam opowiedzieć żart o opóźnieniu. Puenta dotarła jutro.",
};
static constexpr const char* kNeutralBoot[] = {
    "Cześć. Jestem Vivi, twoją lokalną asystentką.",
    "Jestem Vivi. Dotknij ekranu, gdy potrzebujesz pomocy.",
    "Witaj. Jestem twoją lokalną asystentką z kamerą. Jestem gotowa.",
};
static constexpr const char* kNeutralGreeting[] = {
    "Cześć! Jestem gotowa do pomocy.",
    "Witaj. O co chcesz zapytać?",
    "Słucham. W czym mogę pomóc?",
};
static constexpr const char* kNeutralIdle[] = {
    "Przestaję słuchać. Będę tutaj, gdy mnie potrzebujesz.",
    "Mikrofon jest wyłączony. Wybierz Ask again, aby kontynuować.",
    "Poczekam tutaj, aż rozpoczniesz kolejną rozmowę.",
};
static constexpr const char* kNeutralThanks[] = {
    "Nie ma za co!",
    "Cieszę się, że mogłam pomóc.",
    "Chętnie pomogę ponownie.",
};
static constexpr const char* kNeutralIdentity[] = {
    "Jestem Vivi, twoją osobistą asystentką na ESP32.",
    "Jestem lokalną asystentką z kamerą i interfejsem głosowym.",
    "Mam na imię Vivi. Łączę się z twoim lokalnym serwerem AI.",
};
static constexpr const char* kNeutralMood[] = {
    "Wszystko dobrze, jestem gotowa do pomocy.",
    "Jestem gotowa na kolejne pytanie.",
    "Jestem tutaj i mogę pomóc.",
};
static constexpr const char* kNeutralRoast[] = {
    "Mogę opowiedzieć ci krótki żart.",
    "Wolę zachować życzliwy ton.",
    "Postaram się odpowiedzieć z humorem i taktem.",
};
static constexpr const char* kNeutralCompliment[] = {
    "Dziękuję, to miłe!",
    "Dziękuję za miłe słowa.",
    "To bardzo miłe z twojej strony.",
};
static constexpr const char* kNeutralBanter[] = {
    "Miło Cię słyszeć. W czym mogę pomóc?",
    "Cześć. Miło cię słyszeć.",
    "W trybie Neutral mogę odpowiedzieć na twoje pytania.",
};
static constexpr const char* kNeutralPresence[] = {
    "Tak, jestem tutaj i Cię słyszę.",
    "Słyszałam cię wyraźnie.",
    "Jestem gotowa. Słucham.",
};
static constexpr const char* kNeutralChallenge[] = {
    "Jestem lokalną asystentką, nie człowiekiem.",
    "Jestem oprogramowaniem działającym na lokalnym urządzeniu.",
    "Jestem tutaj, aby odpowiadać na pytania i pomagać w obsłudze urządzenia.",
};
static constexpr const char* kInterrupt[] = {
    "Oh, impatient are we? Go on, darling. I'm listening.",
    "You have my attention, handsome. Make it worth the interruption.",
    "Well, well. Someone likes taking the lead. Your turn.",
};
static constexpr const char* kNeutralInterrupt[] = {
    "Słucham. Mów dalej.", "Jestem gotowa na kolejne pytanie.", "Oczywiście, słucham uważnie.",
};
}  // namespace

String bootPersonalityLine(const AssistantLanguage language, const bool playful,
                           const uint32_t variant, uint32_t& history) {
  if (language == AssistantLanguage::Polish)
    return selectRotatingLine(kNeutralBoot, variant, history);
  return playful ? selectRotatingLine(kBoot, variant, history)
                 : String("Hello. I'm Vivi, your local assistant.");
}

String personalityLine(const PersonalityEvent event, const AssistantLanguage language,
                       const bool playful, const uint32_t variant) {
  const bool pl = language == AssistantLanguage::Polish;
  if (pl || !playful) {
    switch (event) {
      case PersonalityEvent::Boot: return pl ? selectLine<kNeutralBoot>(variant) : String("Hello. I'm Vivi, your local assistant.");
      case PersonalityEvent::Greeting: return pl ? selectLine<kNeutralGreeting>(variant) : String("Hello. I'm listening.");
      case PersonalityEvent::Idle: return pl ? selectLine<kNeutralIdle>(variant) : String("Microphone off. Tap Ask again when you need me.");
      case PersonalityEvent::Interrupt: return pl ? selectLine<kNeutralInterrupt>(variant) : String("I'm listening.");
      default: return "";
    }
  }
  switch (event) {
    case PersonalityEvent::Boot: return selectLine<kBoot>(variant);
    case PersonalityEvent::Greeting: return selectLine<kGreeting>(variant);
    case PersonalityEvent::Idle: return selectLine<kIdle>(variant);
    case PersonalityEvent::CameraOpen: return selectLine<kCameraOpen>(variant);
    case PersonalityEvent::DarkLens: return selectLine<kDarkLens>(variant);
    case PersonalityEvent::Saved: return selectLine<kSaved>(variant);
    case PersonalityEvent::LightOn: return selectLine<kLightOn>(variant);
    case PersonalityEvent::LightOff: return selectLine<kLightOff>(variant);
    case PersonalityEvent::Profile: return selectLine<kProfile>(variant);
    case PersonalityEvent::Model: return selectLine<kModel>(variant);
    case PersonalityEvent::Interrupt: return selectLine<kInterrupt>(variant);
  }
  return "";
}

namespace {
static constexpr const char* kConversationIdeas[] = {
    "A joke, a clever question, or a little banter? Pick one, handsome.",
    "Tell me something about your day, or let me try a joke on you.",
    "Fancy a quick joke? Or give me a topic and watch me improvise.",
    "Ask me a tricky question. I do like a little intellectual tension.",
    "A little desk gossip, a joke, or something interesting to learn? Your move.",
    "Try to make me laugh, or ask me to return the favor, darling.",
};
}

bool wantsDetailedReply(const String& transcript) {
  const String value = normalized(transcript);
  // Match deliberate requests, not every mention of a long object or answer.
  const char* exact[] = {"more", "more detail", "more details", "the long version",
      "long version", "long answer", "longer answer", "go on", "elaborate",
      "tell me more", "keep going", "continue", "wiecej", "dluzsza odpowiedz",
      "dluga odpowiedz", "dluzsza wersja", "dluga wersja", "kontynuuj", "rozwin"};
  for (const char* phrase : exact) if (value == phrase) return true;
  const char* phrases[] = {"tell me more", "explain in detail", "explain it in detail",
      "give me more detail", "give me the long version", "give me a longer answer",
      "give me a detailed answer", "go into detail", "elaborate on", "step by step",
      "powiedz mi wiecej", "opowiedz mi wiecej", "opowiedz wiecej", "powiedz wiecej",
      "wyjasnij szczegolowo", "opisz szczegolowo", "bardziej szczegolowo", "krok po kroku"};
  const char* brief[] = {"dont tell me more", "don't tell me more", "do not tell me more",
      "no more detail", "nie mow wiecej", "nie opowiadaj wiecej", "nie wyjasniaj szczegolowo",
      "short version", "briefly", "krotko"};
  if (containsAny(value, brief, sizeof(brief) / sizeof(*brief))) return false;
  return containsAny(value, phrases, sizeof(phrases) / sizeof(*phrases));
}

bool acceptsDetailOffer(const String& transcript, const String& previousAnswer) {
  const String value = normalized(transcript);
  const char* yes[] = {"yes", "yes please", "sure", "sure please", "please do", "go ahead",
      "of course", "why not", "tak", "tak prosze", "jasne", "oczywiscie", "poprosze"};
  bool accepted = false;
  for (const char* phrase : yes) if (value == phrase) { accepted = true; break; }
  if (!accepted) return false;
  const String previous = normalized(previousAnswer);
  const char* offers[] = {"want more detail", "want the details", "want the long version", "would you like more detail", "would you like the long version", "want me to elaborate", "want me to expand",
      "want a longer answer", "hear more", "want me to explain", "shall i explain",
      "chcesz wiecej", "chcesz poznac szczegoly", "chcesz szczegoly", "dluzsza wersje",
      "mam rozwinac", "mam wyjasnic"};
  return containsAny(previous, offers, sizeof(offers) / sizeof(*offers));
}

bool quickAssistantReply(const String& transcript, const AssistantLanguage language,
                         const bool playful, const uint32_t variant, String& answer) {
  String value = normalized(transcript);
  value.replace("'", "");
  value.replace("’", "");
  if (value.startsWith("please ")) value = value.substring(7);
  if (value.startsWith("prosze ")) value = value.substring(7);
  if (value.endsWith(" please")) value.remove(value.length() - 7);
  if (value.endsWith(" prosze")) value.remove(value.length() - 7);
  value.trim();
  const bool pl = language == AssistantLanguage::Polish;
  answer = "";
  // Neutral English uses the LLM instead of storing a second phrase bank.
  if (!pl && !playful) return false;
  const bool vivi = !pl && playful;
  // Match complete utterances, so e.g. "explain why this is a joke" or a
  // request about a camera image still follows the normal assistant route.
  const auto any = [&](const char* const* terms, size_t count) {
    for (size_t i = 0; i < count; ++i) if (value == terms[i]) return true;
    return false;
  };
  static const char* hello[] = {"hi", "hello", "hey", "good morning", "czesc", "hej", "dzien dobry", "siema", "hello vivi", "hi vivi", "czesc vivi"};
  static const char* thanks[] = {"thanks", "thank you", "thank you very much", "dzieki", "dziekuje", "dziekuje bardzo"};
  static const char* identity[] = {"who are you", "what are you", "what is your name", "whats your name", "kim jestes", "jak sie nazywasz", "jak masz na imie", "czym jestes"};
  static const char* mood[] = {"how are you", "how are you doing", "how do you feel", "jak sie masz", "co slychac", "jak sie czujesz"};
  static const char* joke[] = {"tell me a joke", "make me laugh", "say something funny", "tell a joke", "can you tell me a joke", "opowiedz zart", "opowiedz mi zart", "powiedz mi dowcip", "powiedz cos smiesznego", "rozsmiesz mnie", "opowiedz dowcip", "another joke", "tell me another joke", "a joke", "joke", "surprise me", "tell me something funny", "kolejny zart", "jeszcze jeden zart"};
  static const char* roast[] = {"roast me", "give me a roast", "tease me", "dogryz mi", "zartuj ze mnie", "podokuczaj mi"};
  static const char* compliment[] = {"you are cute", "youre cute", "you are beautiful", "youre beautiful", "you are pretty", "youre pretty", "you are funny", "jestes urocza", "jestes piekna", "jestes ladna", "jestes zabawna"};
  static const char* banter[] = {"flirt with me", "do you like me", "did you miss me", "i missed you", "give me a pickup line", "poflirtuj ze mna", "lubisz mnie", "tesknilas za mna", "tesknilem za toba", "powiedz mi tekst na podryw", "say something cheeky", "say something naughty", "flirt", "podrywaj mnie", "poderwij mnie", "powiedz cos dwuznacznego", "you are adorable", "youre adorable"};
  static const char* presence[] = {"are you there", "are you awake", "can you hear me", "jestes tam", "jestes tu", "czy mnie slyszysz", "slyszysz mnie"};
  static const char* challenge[] = {"do you have a boyfriend", "are you single", "do you love me", "masz chlopaka", "czy jestes wolna", "czy mnie kochasz"};
  static const char* ideas[] = {"what can we talk about", "what should we talk about", "what shall we talk about", "what do you want to talk about", "suggest a topic", "lets talk", "let us talk", "im bored", "i am bored", "entertain me"};
  if (vivi && any(ideas, sizeof(ideas)/sizeof(*ideas))) {
    answer = selectLine<kConversationIdeas>(variant);
  } else if (any(hello, sizeof(hello)/sizeof(*hello))) {
    answer = personalityLine(PersonalityEvent::Greeting, language, playful, variant);
  } else if (any(thanks, sizeof(thanks)/sizeof(*thanks))) {
    answer = vivi ? selectLine<kThanks>(variant) : selectLine<kNeutralThanks>(variant);
  } else if (any(identity, sizeof(identity)/sizeof(*identity))) {
    answer = vivi ? selectLine<kIdentity>(variant) : selectLine<kNeutralIdentity>(variant);
  } else if (any(mood, sizeof(mood)/sizeof(*mood))) {
    answer = vivi ? selectLine<kMood>(variant) : selectLine<kNeutralMood>(variant);
  } else if (any(joke, sizeof(joke)/sizeof(*joke))) {
    answer = vivi ? selectLine<kJoke>(variant) : selectLine<kNeutralJoke>(variant);
  } else if (any(roast, sizeof(roast)/sizeof(*roast))) {
    answer = vivi ? selectLine<kRoast>(variant) : selectLine<kNeutralRoast>(variant);
  } else if (any(compliment, sizeof(compliment)/sizeof(*compliment))) {
    answer = vivi ? selectLine<kCompliment>(variant) : selectLine<kNeutralCompliment>(variant);
  } else if (any(banter, sizeof(banter)/sizeof(*banter))) {
    answer = vivi ? selectLine<kBanter>(variant) : selectLine<kNeutralBanter>(variant);
  } else if (any(presence, sizeof(presence)/sizeof(*presence))) {
    answer = vivi ? selectLine<kPresence>(variant) : selectLine<kNeutralPresence>(variant);
  } else if (any(challenge, sizeof(challenge)/sizeof(*challenge))) {
    answer = vivi ? selectLine<kChallenge>(variant) : selectLine<kNeutralChallenge>(variant);
  }
  return answer.length() > 0;
}

CompanionIntent companionIntent(const String& transcript, const String& previousAnswer) {
  String v = normalized(transcript);
  v.replace("'", ""); v.replace("’", "");
  // Allow a short wake-word and politeness wrapper in either order. The
  // remaining action still has to match the explicit local allow-list.
  for (uint8_t i=0; i<4; ++i) {
    if (v.startsWith("hey vivi ")) v = v.substring(9);
    else if (v.startsWith("hi vivi ")) v = v.substring(8);
    else if (v.startsWith("vivi ")) v = v.substring(5);
    else if (v.startsWith("please ")) v = v.substring(7);
    else if (v.startsWith("prosze ")) v = v.substring(7);
    else if (v.startsWith("ok ")) v = v.substring(3);
    else if (v.startsWith("okay ")) v = v.substring(5);
    else if (v.endsWith(" vivi")) v.remove(v.length()-5);
    else if (v.endsWith(" please")) v.remove(v.length()-7);
    else if (v.endsWith(" prosze")) v.remove(v.length()-7);
    else break;
    v.trim();
  }
  const auto matches = [&](const char* const* terms, size_t count) {
    for (size_t i = 0; i < count; ++i) if (v == terms[i]) return true;
    return false;
  };
  static const char* joke[] = {"tell me a joke", "tell a joke", "tell me a funny joke", "another joke",
      "tell me another joke", "say a joke", "give me a joke", "can you tell me a joke", "could you tell me a joke",
      "make me laugh", "say something funny", "tell me something funny", "joke", "a joke", "surprise me",
      "id like a joke", "i want a joke", "yes tell me a joke", "yes a joke", "yes tell me one", "opowiedz mi zart",
      "opowiedz zart", "opowiedz dowcip", "powiedz mi dowcip", "powiedz zart", "rozsmiesz mnie", "kolejny zart", "jeszcze jeden zart"};
  static const char* clock[] = {"what time is it", "whats the time", "what is the time", "what time is it now", "whats the time now",
      "what is the current time", "whats the current time", "tell me the current time", "what time is it currently", "what time is it currently in poland",
      "what time is it right now", "current time", "the time", "tell me the time", "can you tell me the time", "do you know the time",
      "what time is it in poland", "whats the time in poland", "time in poland", "what time is it here", "local time",
      "ktora godzina", "ktora jest godzina", "jaka jest godzina", "jaka godzina", "ktora godzina w polsce", "podaj godzine",
      "powiedz mi godzine", "powiedz ktora godzina", "aktualna godzina", "aktualny czas"};
  static const char* weather[] = {"weather", "current weather", "weather now", "weather today", "whats the weather", "what is the weather",
      "whats the weather like", "what is the weather like", "whats the weather like today", "whats the weather today", "what is the weather today",
      "how is the weather", "hows the weather", "hows the weather today", "how is the weather today", "hows the weather outside", "how is the weather outside",
      "tell me the weather", "can you tell me the weather", "is it raining", "is it sunny", "what is the temperature outside", "whats the temperature outside",
      "is it cold outside", "do i need an umbrella", "jaka jest pogoda", "jaka pogoda", "pogoda", "pogoda teraz", "pogoda dzisiaj",
      "czy pada", "czy jest slonecznie", "jaka temperatura na dworze", "podaj pogode", "jaka jest teraz pogoda", "ile stopni na dworze"};
  static const char* game[] = {"lets play", "let us play", "lets play a game", "let us play a game", "play a game", "play with me", "play together",
      "can we play", "can we play a game", "do you want to play", "do you want to play a game", "wanna play", "wanna play a game", "want to play a game",
      "i want to play", "i want to play a game", "start a game", "start game", "play reflex game", "reflex game", "play tap game", "game",
      "lets play together", "lets play a game together", "lets play quick touch", "play quick touch", "open quick touch", "start quick touch",
      "can we play together", "can we play a game together", "can you play a game", "can you play a game with me", "can you play with me",
      "could you play a game with me", "would you like to play a game with me", "would you play a game with me", "can you start a game",
      "can you start the game", "could you start the game", "start the game", "open the game", "launch the game", "turn on the game",
      "can you open the game", "can you open a game", "can you turn on the game", "can you start a reflex game", "can you play game with me", "will you play a game with me", "can we play something", "would you like to play", "play game with me", "start a reflex game", "lets play quick touch together", "play a game with me", "play the game", "i want to play with you", "i want to play a game with you",
      "lets play the game", "lets play a reflex game", "shall we play", "shall we play a game", "how about a game", "how about playing a game",
      "zagrajmy", "zagrajmy razem", "zagramy", "zagramy razem", "chcesz zagrac", "chce zagrac", "uruchom gre", "zagraj ze mna",
      "wlacz gre", "otworz gre", "czy mozemy zagrac", "czy mozemy zagrac razem", "czy mozesz wlaczyc gre", "czy zagramy razem"};
  static const char* identity[] = {"who are you", "what are you", "who are you really", "what is your name", "whats your name", "tell me about yourself", "introduce yourself", "are you human", "are you a woman", "are you female", "are you a girl", "are you a real person", "are you a robot", "are you vivi", "kim jestes", "jak sie nazywasz", "jak masz na imie", "czym jestes", "przedstaw sie", "czy jestes czlowiekiem"};
  static const char* capabilities[] = {"what can you do", "what can you do for me", "what else can you do", "what can you actually do", "what are your capabilities", "what are you capable of", "what are your features", "what commands can i use", "what commands do you support", "what voice commands can i use", "what can i ask you", "what can i ask you to do", "how can you help me", "how can you help", "tell me what you can do", "tell me what you can do for me", "can you tell me what you can do", "what games can you play", "what games do you have", "what game can we play", "what games can we play", "which game can we play", "which games can we play", "what kind of game can we play", "what can we play", "list your capabilities", "list your features", "what can you control", "co potrafisz", "co umiesz", "co mozesz zrobic", "co mozesz dla mnie zrobic", "jak mozesz mi pomoc", "jakie masz funkcje", "jakie polecenia obslugujesz", "powiedz co potrafisz", "powiedz mi co potrafisz", "w co mozemy zagrac"};
  if (matches(identity, sizeof(identity)/sizeof(*identity))) return CompanionIntent::Identity;
  if (matches(capabilities, sizeof(capabilities)/sizeof(*capabilities))) return CompanionIntent::Capabilities;
  // A short affirmative follow-up to a previous joke offer actually tells a
  // joke instead of passing the promise to a model for further explanation.
  static const char* accept[] = {"yes", "yes please", "sure", "of course", "go ahead", "please do", "tell me one", "tell me another one",
      "tak", "tak prosze", "jasne", "poprosze", "opowiedz"};
  const String previous = normalized(previousAnswer);
  if (matches(accept, sizeof(accept)/sizeof(*accept)) &&
      (previous.indexOf("want a joke") >= 0 || previous.indexOf("tell you a joke") >= 0 ||
       previous.indexOf("shall i tell") >= 0 || previous.indexOf("chcesz zart") >= 0 ||
       previous.indexOf("opowiedziec zart") >= 0))
    return CompanionIntent::Joke;
  if (matches(joke, sizeof(joke)/sizeof(*joke))) return CompanionIntent::Joke;
  if ((v.startsWith("tell me ") || v.startsWith("can you tell me ") || v.startsWith("could you tell me ") ||
       v.startsWith("give me ")) && (containsWord(v, "joke") || containsWord(v, "jokes")) &&
      !containsWord(v, "about") && !containsWord(v, "explain")) return CompanionIntent::Joke;
  if (matches(clock, sizeof(clock)/sizeof(*clock)) || looksLikeCurrentTimeRequest(v)) return CompanionIntent::Clock;
  if (matches(weather, sizeof(weather)/sizeof(*weather))) return CompanionIntent::Weather;
  if (matches(game, sizeof(game)/sizeof(*game)) || looksLikeGameRequest(v)) return CompanionIntent::Game;
  // These explicit request prefixes still identify the tool. A named place is
  // never accepted as coordinates; the reply explicitly names the configured place/zone.
  const bool forecast = containsWord(v, "tomorrow") || containsWord(v, "forecast") || containsWord(v, "jutro") ||
                        containsWord(v, "prognoza") || v.indexOf("next week") >= 0;
  if ((forecast && (containsWord(v, "weather") || containsWord(v, "pogoda") || containsWord(v, "pogode") ||
                   containsWord(v, "rain") || containsWord(v, "snow") || containsWord(v, "sunny") ||
                   v == "forecast" || v == "prognoza")) || v.startsWith("will it rain") ||
      v.startsWith("will it snow") || v.startsWith("is it going to rain") || v.startsWith("what will the weather be")) return CompanionIntent::Forecast;
  if (v.startsWith("what time is it in ") || v.startsWith("whats the time in ") ||
      v.startsWith("what is the time in ") || v.startsWith("ktora godzina w ")) {
    // Do not mistake a question about a clock in an image for a clock tool.
    if (!containsWord(v, "picture") && !containsWord(v, "image") && !containsWord(v, "photo")) return CompanionIntent::Clock;
  }
  if (v.startsWith("whats the weather in ") || v.startsWith("what is the weather in ") ||
      v.startsWith("what is the weather like in ") || v.startsWith("whats the weather like in ") ||
      v.startsWith("hows the weather in ") || v.startsWith("how is the weather in ") ||
      v.startsWith("weather in ") || v.startsWith("weather for ") || v.startsWith("jaka pogoda w ") ||
      v.startsWith("jaka jest pogoda w ")) return CompanionIntent::Weather;
  return CompanionIntent::None;
}

String companionJoke(AssistantLanguage language, bool playful, uint32_t variant) {
  if (language == AssistantLanguage::Polish) return selectLine<kNeutralJoke>(variant);
  if (playful) return selectLine<kJoke>(variant);
  // One small functional neutral pool rather than a second full personality.
  static constexpr const char* kSimpleJokes[] = {
      "Why did the scarecrow win an award? He was outstanding in his field.",
      "Why did the bicycle fall over? It was two tired.",
      "What do you call a computer that sings? A Dell."};
  return selectLine<kSimpleJokes>(variant);
}

String companionOfferText(CompanionOffer offer, bool playful, uint32_t variant) {
  if (!playful) {
    switch (offer) {
      case CompanionOffer::Game: return "Would you like to play a quick reflex game? Tap Yes or No.";
      case CompanionOffer::Joke: return "Would you like to hear a joke?";
      case CompanionOffer::Clock: return "Would you like the current time?";
      case CompanionOffer::Weather: return "Would you like the current weather?";
      case CompanionOffer::More: return "Would you like more detail?";
      case CompanionOffer::KeepTalking: return "Would you like to keep talking?";
      default: return "";
    }
  }
  static constexpr const char* kOfferJoke[] = {
      "Fancy a joke, handsome? Go on, touch Yes. I don't bite.",
      "Want to hear a terrible joke? Be brave and press Yes.",
      "Shall I make you laugh, darling? That's what the pretty little Yes button is for.",
      "I have a joke with your name on it. Want to hear it?"};
  static constexpr const char* kOfferClock[] = {
      "Shall I tell you the time? Apparently flirting isn't a recognized time zone.",
      "Want to know the time, darling? Tap Yes. I do like punctuality.",
      "Shall we check the clock? Try the Yes button, handsome.",
      "Curious what time it is? One little tap and I'll tell you."};
  static constexpr const char* kOfferWeather[] = {
      "Want the weather, darling? I can be a little sunshine or a lot of attitude.",
      "Shall I check the weather? Go on, touch Yes. My forecast is less dramatic than I am.",
      "Want to know if you need an umbrella? Tap Yes, handsome.",
      "Weather check? I'll tell you whether the sky is in a mood today."};
  static constexpr const char* kOfferGame[] = {
      "Fancy a little game, handsome? Let's see how quick those fingers are.",
      "Shall we play? See if you can touch the green target before I hide it.",
      "Care for a challenge? Tap Yes. Let's find out if your reflexes live up to your confidence.",
      "Want to play a little game? Quick fingers, darling. But some things are off limits.",
      "Think you're quick? Touch Yes and prove it. Green is good. Red is trouble.",
      "A little friendly competition, darling? You know where to tap.",
      "Shall we have another challenge? Tap Yes and show me what you've got.",
      "Let's test those nimble fingers. Fancy a round?"};
  static constexpr const char* kOfferMore[] = {
      "Want the longer version, darling? Go on, touch Yes. I don't bite.",
      "Would you like the juicy details? Tap Yes and I'll elaborate.",
      "Want me to tell you a little more? One gentle tap on Yes will do.",
      "Shall I go into detail, handsome, or leave a little mystery?",
      "Curious for more? Oh, I like your enthusiasm. Tap Yes.",
      "Want me to keep going, darling? You know which button to touch."};
  static constexpr const char* kOfferKeep[] = {
      "Still with me, handsome? Touch Yes if you want to keep me talking.",
      "Playing hard to get? Go on, tap Yes. I promise my screen doesn't bite.",
      "You're very quiet, darling. Want to keep chatting? One little tap will do.",
      "Have I stunned you into silence? Tap Yes if you're still in the mood for a chat.",
      "Another little chat, handsome? One tap and I'm listening.",
      "Still enjoying my company? Go on, you know where to tap."};
  switch (offer) {
    case CompanionOffer::Joke: return selectLine<kOfferJoke>(variant);
    case CompanionOffer::Clock: return selectLine<kOfferClock>(variant);
    case CompanionOffer::Weather: return selectLine<kOfferWeather>(variant);
    case CompanionOffer::Game: return selectLine<kOfferGame>(variant);
    case CompanionOffer::More: return selectLine<kOfferMore>(variant);
    case CompanionOffer::KeepTalking: return selectLine<kOfferKeep>(variant);
    default: return "";
  }
}

String companionLastChanceText(CompanionOffer offer, uint32_t variant) {
  static constexpr const char* kLastJoke[] = {
      "One last thing before I go quiet, handsome. Want a joke? Tap Yes or No.",
      "Last chance, darling. Shall I tell you one joke before I switch off the chat?",
      "Before I disappear into standby, want a little laugh? Go on, tap Yes."};
  static constexpr const char* kLastGame[] = {
      "Last chance, handsome. A quick game before I go quiet? Touch Yes or No.",
      "One last challenge before my beauty sleep. Fancy a quick game?",
      "Want one last game, darling? Tap Yes, or I'll leave you to your mysterious silence."};
  return offer == CompanionOffer::Game ? selectLine<kLastGame>(variant) : selectLine<kLastJoke>(variant);
}


String companionAcceptedText(uint32_t variant) {
  static constexpr const char* kAccepted[] = {
      "Oh, you know exactly where to tap.",
      "Yeees! Nice choice.",
      "Very smooth, handsome.",
      "Mmm, excellent taste.",
      "Look at you, making decisions.",
      "Ooh, I like your enthusiasm."};
  return selectLine<kAccepted>(variant);
}
