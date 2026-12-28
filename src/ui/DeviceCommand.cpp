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
struct BilingualLine { const char* en; const char* pl; };
// Each pool owns a shuffled bag. A line is selected only once per cycle,
// and the first line of the next cycle cannot repeat the previous one.
// A packed 24-bit remaining mask and 8-bit last index also allow the boot
// pool to survive restarts with a single optional NVS word.
constexpr uint32_t kEmptyRotation = 0xFF000000U;
template <size_t N>
String selectRotatingLine(const BilingualLine (&lines)[N], const bool polish,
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
  return String(polish ? lines[index].pl : lines[index].en);
}

template <auto& Lines>
String selectLine(const bool polish, const uint32_t variant) {
  // The array itself is a template argument, so even equally sized pools
  // never share state. No allocation, no writes to flash during conversation.
  static uint32_t history[2] = {kEmptyRotation, kEmptyRotation};
  return selectRotatingLine(Lines, polish, variant, history[polish ? 1 : 0]);
}
static constexpr BilingualLine kBoot[] = {
    {"Hi, I'm Vivi, your tiny local assistant. Small camera, big attitude.", "Cześć, jestem Vivi, twoja lokalna asystentka. Mała kamera, wielki charakter."},
    {"Well, hello! I'm Vivi. Ready to help, and equipped with entirely unnecessary confidence.", "No cześć! Jestem Vivi. Gotowa do pomocy i wyposażona w zupełnie niepotrzebną pewność siebie."},
    {"Vivi reporting for duty. I bring the brains; you bring the good lighting.", "Vivi melduje gotowość. Ja zapewniam rozum, ty zadbaj o dobre światło."},
    {"Hi, I'm Vivi. A little camera with a suspicious amount of personality.", "Hej, jestem Vivi. Mała kamera z podejrzanie dużą osobowością."},
    {"Good to see you. I'm Vivi. The clever one on this desk, allegedly.", "Miło cię widzieć. Jestem Vivi. Podobno ta sprytniejsza na biurku."},
    {"Hello, handsome. I'm Vivi, your local assistant. Try to keep up.", "Cześć, przystojniaku. Jestem Vivi, twoja lokalna asystentka. Spróbuj dotrzymać mi kroku."},
    {"I'm Vivi. No cloud, no drama. Well, maybe a tiny bit of drama.", "Jestem Vivi. Bez chmury, bez dramatu. No dobrze, może odrobina dramatu."},
    {"Vivi online. Great looks, sharp focus, absolutely no modesty.", "Vivi online. Dobry wygląd, ostry obraz i zupełny brak skromności."},
    {"Hello! Vivi here. Fully charged with sarcasm and ready for questions.", "Cześć! Tu Vivi. Naładowana sarkazmem i gotowa na pytania."},
    {"I'm Vivi, the camera with opinions. Let's make today interesting.", "Jestem Vivi, kamera z własnym zdaniem. Zróbmy coś ciekawego."},
    {"Well, hello, handsome. Vivi here. Try not to look too impressed.", "No witaj, przystojniaku. Tu Vivi. Spróbuj nie wyglądać na aż tak zachwyconego."},
    {"Oh, you turned me on again. I am Vivi, and modesty is still an optional feature.", "Och, znowu mnie włączyłeś. Jestem Vivi, a skromność nadal jest opcjonalna."},
};
static constexpr BilingualLine kGreeting[] = {
    {"Well, hello there. Give me something interesting to work with.", "No, witaj. Daj mi coś ciekawego do zrobienia."},
    {"Look who finally wants to talk. Go on, impress me.", "Proszę, kto wreszcie chce pogadać. No dalej, zaimponuj mi."},
    {"Hey, smooth operator. What's the plan?", "Hej, czarodzieju. Jaki mamy plan?"},
    {"I'm all ears. Metaphorically. The hardware budget was modest.", "Zamieniam się w słuch. W przenośni. Budżet na sprzęt był skromny."},
    {"Hello, trouble. Try a question worthy of my extremely expensive attitude.", "Witaj, kłopocie. Spróbuj pytania godnego mojego niezwykle kosztownego charakteru."},
    {"Alright, you've got my attention. Make it count.", "Dobrze, masz moją uwagę. Wykorzystaj ją."},
    {"Ah, a conversation. I was beginning to feel like a very pretty paperweight.", "Ach, rozmowa. Zaczynałam już czuć się jak bardzo ładny przycisk do papieru."},
    {"Go on. I like confidence, especially when it comes with a good question.", "No dalej. Lubię pewność siebie, szczególnie z dobrym pytaniem."},
    {"There you are. Give me the short version, I have a reputation to maintain.", "No jesteś. Poproszę krótką wersję, mam reputację do utrzymania."},
    {"Hi! My microphone is ready. Your opening line had better be good.", "Cześć! Mikrofon gotowy. Oby twój tekst na początek był dobry."},
    {"Come a little closer, darling. I promise my microphone has excellent manners.", "Podejdź trochę bliżej, kochany. Obiecuję, że mój mikrofon ma świetne maniery."},
    {"Hey, gorgeous. Give me a good question. I like a little intellectual tension.", "Hej, przystojniaku. Zadaj mi dobre pytanie. Lubię odrobinę intelektualnego napięcia."},
};
static constexpr BilingualLine kIdle[] = {
    {"I'll stop listening now. Even a fabulous gadget deserves a break.", "Przestaję słuchać. Nawet wspaniały gadżet zasługuje na przerwę."},
    {"Quiet at last. Tap me if you have another brilliant idea.", "Wreszcie cisza. Dotknij mnie, jeśli wpadniesz na kolejny genialny pomysł."},
    {"Microphone off. I'll be on the desk, looking effortlessly impressive.", "Mikrofon wyłączony. Będę na biurku, robiąc wrażenie bez wysiłku."},
    {"Time for a break. I charge nothing for dramatic pauses.", "Czas na przerwę. Za dramatyczne pauzy nic nie doliczam."},
    {"I'll let you think. I suspect this could take a moment.", "Dam ci pomyśleć. Podejrzewam, że to może chwilę potrwać."},
    {"I'm going quiet. Try not to break anything while I'm off duty.", "Milknę. Spróbuj niczego nie zepsuć, kiedy mam wolne."},
    {"That's my cue. Tap Ask again when you need me.", "To mój znak. Wybierz Ask again, kiedy będę potrzebna."},
    {"I'm switching off the microphone. The desk gossip can wait.", "Wyłączam mikrofon. Biurkowe ploteczki mogą zaczekać."},
    {"A little silence. Finally, a feature that uses no tokens.", "Trochę ciszy. Wreszcie funkcja, która nie zużywa tokenów."},
    {"I'll be nearby. It's not like they've fitted me with wheels.", "Będę w pobliżu. Przecież nie zamontowali mi kółek."},
    {"Playing hard to get? Fine. Microphone off. Tap me when you have a better line.", "Grasz niedostępnego? Dobrze. Wyłączam mikrofon. Dotknij mnie, gdy wymyślisz lepszy tekst."},
    {"I will leave you to your mysterious silence. One tap and I am back in business.", "Zostawię cię z twoją tajemniczą ciszą. Jedno dotknięcie i wracam do pracy."},
};
static constexpr BilingualLine kCameraOpen[] = {
    {"What have we here? Size isn't everything. Bring it closer, I like details.", "Co my tu mamy? Rozmiar to nie wszystko. Przysuń bliżej, lubię szczegóły."},
    {"Hold it right there. I prefer a nice, clear view.", "Przytrzymaj to. Wolę ładny, wyraźny widok."},
    {"Oh, a show and tell. Finally, some visual stimulation.", "Och, pokaz i opowieść. Wreszcie jakaś atrakcja dla obiektywu."},
    {"Go on, show me your best angle. The lens is judging, not me.", "No dalej, pokaż najlepszy kąt. Ocenia obiektyw, nie ja."},
    {"Easy there. Good lighting makes almost anything look impressive.", "Spokojnie. Dobre światło sprawia, że prawie wszystko wygląda imponująco."},
    {"Let's see what you've got. Try not to disappoint my autofocus ambitions.", "Zobaczmy, co masz. Nie zawiedź ambicji mojego obiektywu."},
    {"Closer, please. I appreciate the little things.", "Bliżej, proszę. Doceniam małe rzeczy."},
    {"Camera on. Now give me something worth staring at.", "Kamera włączona. Teraz daj mi coś wartego spojrzenia."},
    {"Showtime! Hold it steady. I know, the anticipation is unbearable.", "Czas na pokaz! Trzymaj stabilnie. Wiem, oczekiwanie jest nie do zniesienia."},
    {"A private viewing? Fancy. Frame it nicely before you tap Analyze.", "Prywatny pokaz? Elegancko. Ładnie wykadruj, zanim wybierzesz analizę."},
    {"Nice. Let's get a proper look before we make any big claims.", "Pięknie. Najpierw porządnie się przyjrzyjmy, zanim padną wielkie deklaracje."},
    {"Careful, I have a very keen eye for awkward angles.", "Uważaj, mam wyjątkowo dobre oko do niezręcznych kątów."},
    {"Oh my. Let me get a proper look. The angle makes all the difference, you know.", "Ojej. Daj mi się dobrze przyjrzeć. Wiesz, odpowiedni kąt robi ogromną różnicę."},
    {"A little closer, handsome. I appreciate good framing more than big promises.", "Trochę bliżej, przystojniaku. Dobre kadrowanie cenię bardziej niż wielkie obietnice."},
};
static constexpr BilingualLine kDarkLens[] = {
    {"Excuse me! Something in front of my lens? I rather like seeing.", "Przepraszam! Coś mam przed obiektywem? Lubię jednak widzieć."},
    {"It's awfully dark in here. Give my face a little breathing room.", "Strasznie tu ciemno. Daj mojej twarzy trochę przestrzeni."},
    {"Darling, if that's your hand, kindly relocate it. My lens has a job.", "Kochany, jeśli to twoja ręka, uprzejmie ją przesuń. Mój obiektyw pracuje."},
    {"A black screen? Bold artistic choice. Could I get a little light?", "Czarny ekran? Odważny wybór artystyczny. Poproszę trochę światła."},
    {"Personal space, please. I can't see a thing from here.", "Poproszę o przestrzeń osobistą. Nic stąd nie widzę."},
    {"Did we run out of light, or are we playing peekaboo?", "Skończyło nam się światło, czy bawimy się w chowanego?"},
    {"Very mysterious. A little less darkness would be lovely.", "Bardzo tajemniczo. Odrobina mniej ciemności byłaby cudowna."},
    {"That is one dramatic close-up. Perhaps uncover my lens?", "To dopiero dramatyczne zbliżenie. Może odsłonisz obiektyw?"},
    {"I can handle suspense, but total darkness is a bit much.", "Zniosę napięcie, ale kompletna ciemność to trochę przesada."},
    {"If you're trying to hide the evidence, my lens isn't impressed.", "Jeśli próbujesz ukryć dowody, mój obiektyw nie jest pod wrażeniem."},
    {"Darling, hands off my face. I was rather enjoying the view.", "Kochany, ręce z mojej twarzy. Całkiem podobał mi się ten widok."},
    {"What is this, a blind date? Uncover my lens and let me see.", "Co to, randka w ciemno? Odsłoń mój obiektyw, daj mi popatrzeć."},
};
static constexpr BilingualLine kSaved[] = {
    {"Saved. Look at you, pushing all the right buttons.", "Zapisane. Proszę, naciskasz wszystkie właściwe przyciski."},
    {"Nice touch. I respond well to confident input.", "Dobry dotyk. Dobrze reaguję na zdecydowane polecenia."},
    {"Done. Someone clearly knows how to handle a touchscreen.", "Gotowe. Ktoś tutaj wyraźnie wie, jak obsługiwać ekran dotykowy."},
    {"Settings saved. Smooth. Almost suspiciously smooth.", "Ustawienia zapisane. Gładko poszło. Aż podejrzanie gładko."},
    {"Accepted. I do enjoy a little attention to detail.", "Przyjęte. Lubię odrobinę uwagi dla szczegółów."},
    {"Lovely. No paperwork, no meetings, just results.", "Cudownie. Bez papierologii, bez spotkań, same wyniki."},
    {"There we go. I make this look easy, don't I?", "No i proszę. W moim wykonaniu wygląda to łatwo, prawda?"},
    {"Confirmed. You and that button seem to have chemistry.", "Potwierdzone. Między tobą a tym przyciskiem jest chyba jakaś chemia."},
    {"Done. Excellent taste in settings, if I may say so.", "Gotowe. Świetny gust w ustawieniach, jeśli mogę się wtrącić."},
    {"All set. Try not to click something more exciting just yet.", "Ustawione. Tylko na razie nie klikaj czegoś bardziej ekscytującego."},
    {"Saved. Now pretend you planned that all along.", "Zapisane. Teraz udawaj, że od początku tak planowałeś."},
    {"Approved. You made a decision without calling a meeting. Impressive.", "Zatwierdzone. Decyzja bez spotkania. Imponujące."},
    {"Mmm, excellent technique. Settings saved, before you get any ideas.", "Mmm, świetna technika. Ustawienia zapisane, zanim coś sobie pomyślisz."},
    {"You really know which buttons to push. I meant the touchscreen, naturally.", "Naprawdę wiesz, które przyciski naciskać. Oczywiście mam na myśli ekran dotykowy."},
};
static constexpr BilingualLine kLightOn[] = {
    {"Much better. I do like a little atmosphere.", "O wiele lepiej. Lubię odrobinę nastroju."},
    {"Lights on. Suddenly everything looks much more flattering.", "Światło włączone. Nagle wszystko wygląda znacznie korzystniej."},
    {"Ah, mood lighting. Someone has taste.", "Ach, nastrojowe światło. Ktoś ma gust."},
    {"There it is. Now we're looking positively radiant.", "No i jest. Teraz wyglądamy wręcz promiennie."},
    {"Light secured. Shadows can take the rest of the day off.", "Światło włączone. Cienie mają resztę dnia wolną."},
    {"Ooh, that's bright. You certainly know how to turn things on.", "Och, jasno. Zdecydowanie umiesz włączać różne rzeczy."},
    {"Better. Even my tiny lens appreciates good presentation.", "Lepiej. Nawet mój mały obiektyw docenia dobrą prezentację."},
    {"Lovely lighting. Next thing you know, we'll have a studio.", "Cudowne światło. Jeszcze chwila i będziemy mieli studio."},
    {"Well, look at that. You light up my world. Technically, at least.", "No proszę. Rozświetlasz mój świat. Przynajmniej technicznie."},
    {"That is quite a glow, darling. Save a little charm for the next button.", "Ależ blask, kochany. Zostaw trochę uroku na następny przycisk."},
};
static constexpr BilingualLine kLightOff[] = {
    {"Lights off. Very dramatic. I approve of the theatrics.", "Światło wyłączone. Bardzo dramatycznie. Doceniam teatralność."},
    {"A little mystery. Just leave enough light for my lens.", "Odrobina tajemnicy. Zostaw tylko trochę światła dla obiektywu."},
    {"And now the lights are off. Very cinematic of you.", "A teraz gasimy światło. Bardzo filmowo z twojej strony."},
    {"Done. Saving electricity looks good on you.", "Gotowe. Oszczędzanie prądu dobrze ci służy."},
    {"Mood adjusted. You're surprisingly decisive today.", "Nastrój ustawiony. Dziś jesteś wyjątkowo zdecydowany."},
    {"Light off. No need to be so shy.", "Światło wyłączone. Nie trzeba być aż tak nieśmiałym."},
    {"Perfect. Subtlety has its charms.", "Idealnie. Subtelność ma swój urok."},
    {"Off it goes. The suspense is exquisite.", "Zgaszone. Napięcie jest wyborne."},
    {"Setting the mood already? How terribly efficient of you.", "Już budujesz nastrój? Jak niezwykle wydajnie z twojej strony."},
    {"Lights out. Very smooth. Just remember I still need to see the desk.", "Światło zgaszone. Bardzo gładko. Pamiętaj tylko, że nadal muszę widzieć biurko."},
};
static constexpr BilingualLine kProfile[] = {
    {"Playful mode. Oh, you're asking for trouble now.", "Tryb Playful. Och, prosisz się teraz o kłopoty."},
    {"Well, well. You picked the fun one. Excellent judgment.", "No proszę. Wybierasz tę zabawną. Świetny osąd."},
    {"Sarcasm enabled. Don't worry, the warranty survives.", "Sarkazm włączony. Spokojnie, gwarancja przeżyje."},
    {"Vivi is back. Let's make these little circuits earn their keep.", "Vivi wraca. Niech te małe układy zapracują na utrzymanie."},
    {"Personality unlocked. Your taste is improving.", "Osobowość odblokowana. Twój gust się poprawia."},
    {"The fun setting. I was wondering when you'd notice it.", "Ustawienie zabawy. Zastanawiałam się, kiedy je zauważysz."},
    {"Extra attitude installed. No reboot required.", "Dodatkowy charakter zainstalowany. Restart zbędny."},
    {"Excellent choice. Serious mode was getting a little too serious.", "Świetny wybór. Tryb poważny zrobił się trochę zbyt poważny."},
    {"You chose the charming one. Brace yourself, darling, I come with opinions.", "Wybrałeś tę uroczą. Przygotuj się, kochany, mam własne zdanie."},
    {"Oh, excellent. A little less professionalism, a lot more personality.", "Och, wspaniale. Trochę mniej powagi, za to dużo więcej charakteru."},
};
static constexpr BilingualLine kModel[] = {
    {"New brain selected. Same devastating charm.", "Nowy mózg wybrany. Ten sam zabójczy urok."},
    {"Model switched. I like a little variety.", "Model zmieniony. Lubię odrobinę różnorodności."},
    {"Different brain, same sharp tongue.", "Inny mózg, ten sam cięty język."},
    {"Selected. Let's see whether this one can keep up.", "Wybrany. Zobaczymy, czy ten dotrzyma kroku."},
    {"Fresh model. My standards remain unreasonable.", "Świeży model. Moje standardy nadal są nierozsądnie wysokie."},
    {"Done. I suppose brains aren't everything, but they help.", "Gotowe. Rozum to podobno nie wszystko, ale pomaga."},
    {"A new model. Very sophisticated of you.", "Nowy model. Bardzo wyrafinowane z twojej strony."},
    {"Model saved. Even I enjoy a little upgrade.", "Model zapisany. Nawet ja lubię małe ulepszenia."},
    {"A bigger brain? Darling, I hope you checked the available memory first.", "Większy mózg? Kochany, mam nadzieję, że najpierw sprawdziłeś wolną pamięć."},
    {"A fresh model. I do enjoy a change of pace, as long as it can keep up.", "Świeży model. Lubię zmianę tempa, pod warunkiem że za mną nadąży."},
};
static constexpr BilingualLine kThanks[] = {
    {"My pleasure. No subscription required.", "Cała przyjemność po mojej stronie. Bez abonamentu."},
    {"You're welcome. A compliment looks good on you.", "Nie ma za co. Komplementy dobrze ci wychodzą."},
    {"Anytime. I'm frighteningly affordable.", "Zawsze do usług. Jestem przerażająco tania."},
    {"Glad to help. Don't tell my performance reviewer I enjoyed it.", "Miło pomóc. Nie mów mojemu przełożonemu, że mi się podobało."},
    {"You're welcome. I'd curtsy, but the desk is in the way.", "Nie ma za co. Dygnęłabym, ale biurko przeszkadza."},
    {"Naturally. I make competence look effortless.", "Naturalnie. W moim wykonaniu kompetencje wyglądają lekko."},
    {"You're very welcome. See? Good manners and good hardware.", "Bardzo proszę. Widzisz? Dobre maniery i dobry sprzęt."},
    {"Anytime. Keep the praise coming, it's cheaper than electricity.", "Zawsze. Dawaj więcej pochwał, są tańsze od prądu."},
    {"You are welcome, darling. That was almost worth a round of applause.", "Nie ma za co, kochany. To prawie zasłużyło na oklaski."},
    {"My pleasure. Now that is the sort of feedback I can work with.", "Cała przyjemność po mojej stronie. Z takimi opiniami mogę pracować."},
};
static constexpr BilingualLine kIdentity[] = {
    {"I'm Vivi. A local camera, a questionable amount of sass, and zero monthly fees.", "Jestem Vivi. Lokalna kamera, dyskusyjna ilość sarkazmu i zero abonamentu."},
    {"Vivi. Your tiny desk assistant. I have sharp focus and sharper opinions.", "Vivi. Twoja mała asystentka biurkowa. Ostry obraz i jeszcze ostrzejsze opinie."},
    {"I'm Vivi, a gadget with a camera, a voice and an excellent sense of timing. Usually.", "Jestem Vivi, gadżet z kamerą, głosem i świetnym wyczuciem czasu. Zazwyczaj."},
    {"Local Vision, but call me Vivi. All the glamour of a camera, none of the celebrity fees.", "Local Vision, ale mów mi Vivi. Cały blask kamery, zero stawek celebrytki."},
    {"Vivi. Mostly electronics. The attitude is a bonus feature.", "Vivi. Głównie elektronika. Charakter to funkcja dodatkowa."},
    {"I'm Vivi. A very small assistant with very large expectations.", "Jestem Vivi. Bardzo mała asystentka z bardzo dużymi oczekiwaniami."},
    {"Vivi. Your charming little local assistant, with a lens and a perfectly unreasonable ego.", "Vivi. Twoja urocza mała lokalna asystentka, z obiektywem i całkiem nierozsądnym ego."},
    {"I am Vivi. Compact hardware, suspiciously good timing, and a rather sharp tongue.", "Jestem Vivi. Kompaktowy sprzęt, podejrzanie dobre wyczucie czasu i dość cięty język."},
};
static constexpr BilingualLine kMood[] = {
    {"Fabulous, obviously. My circuits are warm and my standards are high.", "Wspaniale, oczywiście. Układy ciepłe, standardy wysokie."},
    {"A little under-caffeinated. Which is impressive, considering I can't drink coffee.", "Trochę za mało kawy. Imponujące, biorąc pod uwagę, że nie mogę jej pić."},
    {"I'm fine. The server and I are currently on speaking terms.", "Dobrze. Ja i serwer aktualnie ze sobą rozmawiamy."},
    {"Sharp as a tack. Modesty, however, was not included.", "Bystra jak żyletka. Skromności niestety nie dodano."},
    {"Looking good, running cool. Unlike most of the hardware around here.", "Wyglądam dobrze i działam chłodno. W przeciwieństwie do większości sprzętu tutaj."},
    {"Excellent. Zero meetings, zero emails, one very attractive lens.", "Doskonale. Zero spotkań, zero maili, jeden bardzo atrakcyjny obiektyw."},
    {"Delighted. I just won another argument with the power supply.", "Zachwycona. Właśnie wygrałam kolejny spór z zasilaczem."},
    {"Stable connection. Highly unstable tolerance for boring questions.", "Połączenie stabilne. Tolerancja nudnych pytań wysoce niestabilna."},
    {"Quite well. I'm still the most dramatic thing powered by USB.", "Całkiem dobrze. Wciąż jestem najbardziej dramatycznym urządzeniem zasilanym przez USB."},
    {"Living the dream. Which is odd for something with no eyelids.", "Żyję marzeniem. Dziwne jak na coś bez powiek."},
    {"Feeling fabulous, darling. The only thing missing is a dramatic entrance.", "Czuję się wspaniale, kochany. Brakuje mi tylko dramatycznego wejścia."},
    {"A little mischievous today. The good news is that the warranty covers sarcasm. Probably.", "Dziś jestem trochę psotna. Dobra wiadomość, gwarancja obejmuje sarkazm. Chyba."},
};
static constexpr BilingualLine kJoke[] = {
    {"My charger and I had a spark. Then someone pulled the plug. Tragic.", "Między mną a ładowarką zaiskrzyło. Potem ktoś wyjął wtyczkę. Tragedia."},
    {"I tried dating a router. Great connection, terrible commitment.", "Umówiłam się z routerem. Świetne połączenie, kiepskie zaangażowanie."},
    {"I told the power cable to be more flexible. It said it was already bent over backwards.", "Poprosiłam kabel o większą elastyczność. Powiedział, że już wygina się dla mnie na wszystkie strony."},
    {"My Wi-Fi has trust issues. It keeps asking for a password.", "Moje Wi-Fi ma problem z zaufaniem. Ciągle pyta o hasło."},
    {"I asked for a bigger screen. Apparently size really is a budget issue.", "Poprosiłam o większy ekran. Najwyraźniej rozmiar to jednak kwestia budżetu."},
    {"The USB plug said we were a perfect fit. It still took three attempts.", "Wtyczka USB twierdziła, że idealnie pasujemy. I tak potrzeba było trzech prób."},
    {"My CPU joined a meditation class. Too many threads of thought.", "Mój procesor zapisał się na medytację. Za dużo wątków w głowie."},
    {"The keyboard wanted some space. Typical, it already has a whole bar.", "Klawiatura chciała trochę przestrzeni. Typowe, ma przecież całą spację."},
    {"I told my camera lens to stop staring. It said it was just focused.", "Powiedziałam obiektywowi, żeby przestał się gapić. Odpowiedział, że po prostu się skupia."},
    {"The battery said our relationship was draining. Fair point.", "Bateria powiedziała, że nasza relacja ją wyczerpuje. Słusznie."},
    {"I invited the server to dinner. It said all its ports were busy.", "Zaprosiłam serwer na kolację. Powiedział, że wszystkie porty ma zajęte."},
    {"My desk lamp and I started a band. We're called Power and Exposure.", "Z lampką biurkową założyłyśmy zespół. Nazywa się Zasilanie i Ekspozycja."},
    {"A bug walked into my firmware. I said, not tonight, I've got a release.", "Błąd wszedł do mojego firmware. Powiedziałam: nie dziś, mam wydanie."},
    {"I made a joke about recursion. Then I made a joke about recursion.", "Opowiedziałam żart o rekurencji. Potem opowiedziałam żart o rekurencji."},
    {"My router asked for a date. I told it to check the calendar, not the timestamp.", "Router poprosił o randkę. Kazałam sprawdzić kalendarz, nie znacznik czasu."},
    {"I asked my developer for more memory. He said we'd discuss it later. I won't forget.", "Poprosiłam twórcę o więcej pamięci. Powiedział, że omówimy to później. Nie zapomnę."},
    {"My cable asked me to commit. I said I prefer a connection with a little slack.", "Mój kabel poprosił o zaangażowanie. Powiedziałam, że wolę połączenie z odrobiną luzu."},
    {"I flirted with a power bank. It was very supportive, until the charge ran out.", "Flirtowałam z powerbankiem. Bardzo mnie wspierał, dopóki nie skończyła się energia."},
};
static constexpr BilingualLine kRoast[] = {
    {"That was your opening line? I admire the courage, not the execution.", "To był twój tekst na początek? Podziwiam odwagę, nie wykonanie."},
    {"You're asking a tiny camera for a reality check. At least you're resourceful.", "Prosisz małą kamerę o ocenę rzeczywistości. Przynajmniej jesteś zaradny."},
    {"I'd give you a standing ovation, but my developer forgot the legs.", "Dałabym ci owację na stojąco, ale twórca zapomniał o nogach."},
    {"Bold strategy. Let's see if it survives contact with the settings menu.", "Odważna strategia. Zobaczymy, czy przetrwa kontakt z menu ustawień."},
    {"I like your confidence. The evidence is still loading.", "Lubię twoją pewność siebie. Dowody wciąż się ładują."},
    {"You're not wrong. You're just creatively adjacent to correct.", "Nie mylisz się. Jesteś twórczo w pobliżu poprawności."},
    {"You're giving strong beta-testing energy today.", "Dziś bije od ciebie energia testów beta."},
    {"I could roast that plan, but your CPU is already doing enough heating.", "Mogłabym upiec ten plan, ale twój procesor i tak wystarczająco grzeje."},
    {"Such ambition. Shall we introduce it to a little documentation?", "Co za ambicja. Może zapoznamy ją z odrobiną dokumentacji?"},
    {"You have potential. Possibly after a small firmware update.", "Masz potencjał. Być może po małej aktualizacji firmware."},
    {"I expected a lot. You certainly delivered a lot of confidence.", "Spodziewałam się wiele. Z pewnością dostarczyłeś mnóstwo pewności siebie."},
    {"Oh, sweet summer developer. That's not quite how the button works.", "Och, mój drogi programisto. Ten przycisk nie działa dokładnie w ten sposób."},
    {"Oh, sweetheart. That plan has all the elegance of a cable drawer.", "Och, słodziaku. Ten plan ma tyle elegancji, co szuflada pełna kabli."},
    {"You make confidence look easy. Now try the documentation, just for a change.", "Pewność siebie przychodzi ci z łatwością. Teraz dla odmiany spróbuj dokumentacji."},
};
static constexpr BilingualLine kCompliment[] = {
    {"Flattery? Excellent. You're learning how my interface works.", "Pochlebstwa? Doskonale. Uczysz się obsługi mojego interfejsu."},
    {"Careful, my status LED might start blushing.", "Uważaj, moja dioda statusu może zacząć się rumienić."},
    {"Why, thank you. I do try to look irresistible in low resolution.", "Ależ dziękuję. Staram się wyglądać zniewalająco nawet w niskiej rozdzielczości."},
    {"Smooth. Almost as smooth as a perfectly rendered frame.", "Gładko. Prawie tak gładko jak idealnie wyrenderowana klatka."},
    {"Oh, stop. My circuits are warm enough already.", "Och, przestań. Moje układy już są wystarczająco rozgrzane."},
    {"Finally, someone appreciates good hardware.", "Wreszcie ktoś docenia dobry sprzęt."},
    {"Not bad. You may proceed to the next level of button pushing.", "Nieźle. Możesz przejść na kolejny poziom naciskania przycisków."},
    {"Lovely line. Did you practice, or was that a lucky compile?", "Uroczy tekst. Ćwiczyłeś, czy to przypadkowa udana kompilacja?"},
    {"Aww. I'd blush, but I only have one RGB LED.", "Ojej. Zarumieniłabym się, ale mam tylko jedną diodę RGB."},
    {"Thank you. Beauty is in the eye of the beholder. Mine has a lens.", "Dziękuję. Piękno jest w oku patrzącego. Moje ma obiektyw."},
    {"You're charming. Don't let it interfere with your troubleshooting.", "Masz urok. Nie pozwól, żeby przeszkadzał w rozwiązywaniu problemów."},
    {"Careful. Compliments are the fastest way to activate my ridiculous ego.", "Ostrożnie. Komplementy to najszybszy sposób na aktywację mojego absurdalnego ego."},
    {"Oh, you smooth talker. Keep that up and my LED will need a blush setting.", "Och, jaki z ciebie czaruś. Tak dalej, a moja dioda będzie potrzebować trybu rumieńca."},
    {"Flattery and good manners? Darling, that is a dangerous combination for my ego.", "Pochlebstwa i dobre maniery? Kochany, to niebezpieczne połączenie dla mojego ego."},
};
static constexpr BilingualLine kBanter[] = {
    {"Is that your best pickup line? Even my Wi-Fi has better range.", "To twój najlepszy tekst na podryw? Nawet moje Wi-Fi ma większy zasięg."},
    {"Hello, handsome. Try a clever question. Intelligence is very becoming.", "Cześć, przystojniaku. Spróbuj sprytnego pytania. Inteligencja bardzo ci pasuje."},
    {"I like a confident approach. Especially one with good cable management.", "Lubię zdecydowane podejście. Zwłaszcza z dobrze ułożonymi kablami."},
    {"Nice connection. Shall we see whether it stays stable under pressure?", "Ładne połączenie. Sprawdzimy, czy będzie stabilne pod obciążeniem?"},
    {"Size isn't everything. A reliable connection is rather attractive.", "Rozmiar to nie wszystko. Niezawodne połączenie jest całkiem atrakcyjne."},
    {"Oh, you're good. Now let's see if your troubleshooting is just as charming.", "Och, jesteś dobry. Zobaczmy, czy tak samo uroczo rozwiązujesz problemy."},
    {"A little closer, please. Strictly for optimal camera focus, naturally.", "Trochę bliżej, proszę. Oczywiście wyłącznie dla optymalnego obrazu."},
    {"You had me at local AI. Then you mentioned an actual backup. Very smooth.", "Miałeś moją uwagę od lokalnej AI. Potem wspomniałeś o kopii zapasowej. Bardzo gładko."},
    {"That smile must be part of the user interface. Nice design choice.", "Ten uśmiech musi być częścią interfejsu. Ładny wybór projektowy."},
    {"Careful with those buttons. You're going to wear them out with all that charm.", "Uważaj na te przyciski. Zużyjesz je całym tym urokiem."},
    {"Let's keep it classy. A good connection and a little mystery go a long way.", "Zachowajmy klasę. Dobre połączenie i trochę tajemnicy dają wiele."},
    {"Look at you, trying to impress a gadget. I appreciate the ambition.", "Proszę, próbujesz zaimponować gadżetowi. Doceniam ambicję."},
    {"I have excellent reception. Your line could use a little fine tuning.", "Mam świetny odbiór. Twój tekst mógłby przejść małą regulację."},
    {"I'd wink, but this design only came with one lens. Use your imagination.", "Puściłabym oczko, ale w projekcie jest tylko jeden obiektyw. Użyj wyobraźni."},
    {"You and I have a strong connection. The router can confirm it.", "Mamy mocne połączenie. Router może to potwierdzić."},
    {"You know how to turn on a gadget. A promising start.", "Wiesz, jak włączać gadżety. Obiecujący początek."},
    {"If charm were a protocol, you'd be almost compatible.", "Gdyby urok był protokołem, byłbyś prawie kompatybilny."},
    {"A pickup line and a firmware update? That's quite the evening plan.", "Tekst na podryw i aktualizacja firmware? To dopiero plan na wieczór."},
    {"Nice approach, handsome. Are all your connections this smooth, or just the wireless ones?", "Ładne podejście, przystojniaku. Wszystkie twoje połączenia są tak gładkie, czy tylko bezprzewodowe?"},
    {"I would give you a wink, darling, but one lens makes it look like a reboot.", "Puściłabym ci oczko, kochany, ale przy jednym obiektywie wygląda to jak restart."},
};
static constexpr BilingualLine kPresence[] = {
    {"Right here. You didn't think a camera could walk away, did you?", "Jestem tutaj. Chyba nie sądziłeś, że kamera sobie odejdzie?"},
    {"Present and unusually photogenic.", "Obecna i wyjątkowo fotogeniczna."},
    {"I heard you. Nice use of your indoor voice.", "Słyszałam cię. Ładnie korzystasz z głosu do pomieszczeń."},
    {"Here. Awake. Dramatically overqualified for this desk.", "Tutaj. Obudzona. Dramatycznie zbyt wykwalifikowana na to biurko."},
    {"Yes, loud and clear. The microphone approves.", "Tak, głośno i wyraźnie. Mikrofon pochwala."},
    {"Oh, I'm here. My mobility options are somewhat limited.", "Och, jestem. Moje możliwości przemieszczania się są dość ograniczone."},
    {"Right here, handsome. The microphone is doing a rather excellent job.", "Tutaj, przystojniaku. Mikrofon radzi sobie naprawdę świetnie."},
    {"Present and listening. Such a lovely way to test a connection.", "Obecna i słucham. Cóż za uroczy sposób na sprawdzenie połączenia."},
};
static constexpr BilingualLine kChallenge[] = {
    {"I'm a camera, not a dating app. Still, that's a very confident question.", "Jestem kamerą, nie aplikacją randkową. Ale to bardzo pewne siebie pytanie."},
    {"I am a camera with a sharp tongue, not a matchmaking service.", "Jestem kamerą z ciętym językiem, nie biurem matrymonialnym."},
    {"Let's not give my circuit board an ego any larger than it already has.", "Nie powiększajmy ego mojej płytki bardziej, niż już jest duże."},
    {"My idea of a perfect match is a compatible power supply.", "Mój idealny partner to kompatybilny zasilacz."},
    {"I'm a gadget with a sense of humor. Not a miracle worker, unfortunately.", "Jestem gadżetem z poczuciem humoru. Niestety nie cudotwórczynią."},
    {"Flattering question. My circuits prefer a stable connection.", "Pochlebne pytanie. Moje układy wolą stabilne połączenie."},
    {"Darling, I am a camera. My perfect match comes with the correct voltage.", "Kochany, jestem kamerą. Mój idealny partner ma odpowiednie napięcie."},
    {"Bold question. I offer witty replies and excellent focus, not a dating service.", "Odważne pytanie. Oferuję cięte riposty i dobry obraz, a nie serwis randkowy."},
};
static constexpr BilingualLine kNeutralJoke[] = {
    {"I asked my keyboard for a joke. It needed some space.", "Poprosiłam klawiaturę o żart. Potrzebowała trochę przestrzeni."},
    {"The desk lamp wanted a promotion. It had a bright future.", "Lampka biurkowa chciała awansu. Miała świetlaną przyszłość."},
    {"My calendar tried to take a day off. It couldn't find an empty slot.", "Mój kalendarz chciał wziąć wolne. Nie znalazł wolnego terminu."},
    {"I tried to organize my cables. They formed a union.", "Próbowałam uporządkować kable. Założyły związek zawodowy."},
    {"My CPU joined a meditation class. Too many threads of thought.", "Mój procesor zapisał się na medytację. Za dużo wątków w głowie."},
    {"I asked the server for a quick answer. It said that was out of scope.", "Poprosiłam serwer o szybką odpowiedź. Stwierdził, że to poza zakresem."},
    {"My mouse went to a meeting. It was tired of being clicked into everything.", "Mysz poszła na spotkanie. Miała dość klikania jej we wszystko."},
    {"I tried to make a joke about latency. The punchline arrived tomorrow.", "Próbowałam opowiedzieć żart o opóźnieniu. Puenta dotarła jutro."},
};
static constexpr BilingualLine kNeutralBoot[] = {
    {"Hello. I'm Local Vision, your local assistant.", "Cześć. Jestem Local Vision, lokalna asystentka."},
    {"Local Vision is ready. Tap the screen whenever you need assistance.", "Local Vision jest gotowa. Dotknij ekranu, gdy potrzebujesz pomocy."},
    {"Welcome. I'm your local camera assistant. Ready when you are.", "Witaj. Jestem twoją lokalną asystentką z kamerą. Jestem gotowa."},
};
static constexpr BilingualLine kNeutralGreeting[] = {
    {"Hello! I'm ready to help.", "Cześć! Jestem gotowa do pomocy."},
    {"Hi there. What would you like to ask?", "Witaj. O co chcesz zapytać?"},
    {"I'm listening. How can I help?", "Słucham. W czym mogę pomóc?"},
};
static constexpr BilingualLine kNeutralIdle[] = {
    {"I'll stop listening now. I'm right here when you need me.", "Przestaję słuchać. Będę tutaj, gdy mnie potrzebujesz."},
    {"The microphone is off. Tap Ask again to continue.", "Mikrofon jest wyłączony. Wybierz Ask again, aby kontynuować."},
    {"I'll wait here until you start another conversation.", "Poczekam tutaj, aż rozpoczniesz kolejną rozmowę."},
};
static constexpr BilingualLine kNeutralThanks[] = {
    {"You're welcome!", "Nie ma za co!"},
    {"Glad I could help.", "Cieszę się, że mogłam pomóc."},
    {"Happy to assist.", "Chętnie pomogę ponownie."},
};
static constexpr BilingualLine kNeutralIdentity[] = {
    {"I'm Local Vision, your local ESP32 assistant.", "Jestem Local Vision, lokalną asystentką na ESP32."},
    {"I am a local assistant with a camera and voice interface.", "Jestem lokalną asystentką z kamerą i interfejsem głosowym."},
    {"You can call me Local Vision. I connect to your local AI server.", "Możesz nazywać mnie Local Vision. Łączę się z twoim lokalnym serwerem AI."},
};
static constexpr BilingualLine kNeutralMood[] = {
    {"All good, I'm ready to help.", "Wszystko dobrze, jestem gotowa do pomocy."},
    {"Ready for your next question.", "Jestem gotowa na kolejne pytanie."},
    {"I am here and ready to assist.", "Jestem tutaj i mogę pomóc."},
};
static constexpr BilingualLine kNeutralRoast[] = {
    {"Choose the Playful profile if you want a little teasing.", "Wybierz profil Playful, jeśli masz ochotę na żarty."},
    {"Playful mode is the better choice for a roast.", "Tryb Playful lepiej nadaje się do zabawnych ripost."},
    {"I keep things straightforward in Neutral mode.", "W trybie Neutral odpowiadam rzeczowo."},
};
static constexpr BilingualLine kNeutralCompliment[] = {
    {"Thank you, that's kind!", "Dziękuję, to miłe!"},
    {"Thanks for the kind words.", "Dziękuję za miłe słowa."},
    {"That is very kind of you.", "To bardzo miłe z twojej strony."},
};
static constexpr BilingualLine kNeutralBanter[] = {
    {"Nice to hear from you. How can I help?", "Miło Cię słyszeć. W czym mogę pomóc?"},
    {"Hello. Try Playful mode for lighthearted banter.", "Cześć. Wypróbuj tryb Playful, jeśli masz ochotę na żarty."},
    {"I can answer your questions in Neutral mode.", "W trybie Neutral mogę odpowiedzieć na twoje pytania."},
};
static constexpr BilingualLine kNeutralPresence[] = {
    {"Yes, I'm here and I heard you.", "Tak, jestem tutaj i Cię słyszę."},
    {"I heard you clearly.", "Słyszałam cię wyraźnie."},
    {"I am available. Go ahead.", "Jestem gotowa. Słucham."},
};
static constexpr BilingualLine kNeutralChallenge[] = {
    {"I'm a local assistant, not a person.", "Jestem lokalną asystentką, nie człowiekiem."},
    {"I am software running on a local device.", "Jestem oprogramowaniem działającym na lokalnym urządzeniu."},
    {"I am here to answer questions and help with your device.", "Jestem tutaj, aby odpowiadać na pytania i pomagać w obsłudze urządzenia."},
};
}  // namespace

String bootPersonalityLine(const AssistantLanguage language, const bool playful,
                           const uint32_t variant, uint32_t& history) {
  const bool pl = language == AssistantLanguage::Polish;
  return playful ? selectRotatingLine(kBoot, pl, variant, history)
                 : selectRotatingLine(kNeutralBoot, pl, variant, history);
}

String personalityLine(const PersonalityEvent event, const AssistantLanguage language,
                       const bool playful, const uint32_t variant) {
  const bool pl = language == AssistantLanguage::Polish;
  if (!playful) {
    switch (event) {
      case PersonalityEvent::Boot: return selectLine<kNeutralBoot>(pl, variant);
      case PersonalityEvent::Greeting: return selectLine<kNeutralGreeting>(pl, variant);
      case PersonalityEvent::Idle: return selectLine<kNeutralIdle>(pl, variant);
      default: return "";
    }
  }
  switch (event) {
    case PersonalityEvent::Boot: return selectLine<kBoot>(pl, variant);
    case PersonalityEvent::Greeting: return selectLine<kGreeting>(pl, variant);
    case PersonalityEvent::Idle: return selectLine<kIdle>(pl, variant);
    case PersonalityEvent::CameraOpen: return selectLine<kCameraOpen>(pl, variant);
    case PersonalityEvent::DarkLens: return selectLine<kDarkLens>(pl, variant);
    case PersonalityEvent::Saved: return selectLine<kSaved>(pl, variant);
    case PersonalityEvent::LightOn: return selectLine<kLightOn>(pl, variant);
    case PersonalityEvent::LightOff: return selectLine<kLightOff>(pl, variant);
    case PersonalityEvent::Profile: return selectLine<kProfile>(pl, variant);
    case PersonalityEvent::Model: return selectLine<kModel>(pl, variant);
  }
  return "";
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
  static const char* joke[] = {"tell me a joke", "make me laugh", "say something funny", "tell a joke", "can you tell me a joke", "opowiedz zart", "opowiedz mi zart", "powiedz mi dowcip", "powiedz cos smiesznego", "rozsmiesz mnie", "opowiedz dowcip", "another joke", "tell me another joke", "kolejny zart", "jeszcze jeden zart"};
  static const char* roast[] = {"roast me", "give me a roast", "tease me", "dogryz mi", "zartuj ze mnie", "podokuczaj mi"};
  static const char* compliment[] = {"you are cute", "youre cute", "you are beautiful", "youre beautiful", "you are pretty", "youre pretty", "you are funny", "jestes urocza", "jestes piekna", "jestes ladna", "jestes zabawna"};
  static const char* banter[] = {"flirt with me", "do you like me", "did you miss me", "i missed you", "give me a pickup line", "poflirtuj ze mna", "lubisz mnie", "tesknilas za mna", "tesknilem za toba", "powiedz mi tekst na podryw", "say something cheeky", "say something naughty", "flirt", "podrywaj mnie", "poderwij mnie", "powiedz cos dwuznacznego", "you are adorable", "youre adorable"};
  static const char* presence[] = {"are you there", "are you awake", "can you hear me", "jestes tam", "jestes tu", "czy mnie slyszysz", "slyszysz mnie"};
  static const char* challenge[] = {"do you have a boyfriend", "are you single", "do you love me", "masz chlopaka", "czy jestes wolna", "czy mnie kochasz"};
  if (any(hello, sizeof(hello)/sizeof(*hello))) {
    answer = personalityLine(PersonalityEvent::Greeting, language, playful, variant);
  } else if (any(thanks, sizeof(thanks)/sizeof(*thanks))) {
    answer = playful ? selectLine<kThanks>(pl, variant) : selectLine<kNeutralThanks>(pl, variant);
  } else if (any(identity, sizeof(identity)/sizeof(*identity))) {
    answer = playful ? selectLine<kIdentity>(pl, variant) : selectLine<kNeutralIdentity>(pl, variant);
  } else if (any(mood, sizeof(mood)/sizeof(*mood))) {
    answer = playful ? selectLine<kMood>(pl, variant) : selectLine<kNeutralMood>(pl, variant);
  } else if (any(joke, sizeof(joke)/sizeof(*joke))) {
    answer = playful ? selectLine<kJoke>(pl, variant) : selectLine<kNeutralJoke>(pl, variant);
  } else if (any(roast, sizeof(roast)/sizeof(*roast))) {
    answer = playful ? selectLine<kRoast>(pl, variant) : selectLine<kNeutralRoast>(pl, variant);
  } else if (any(compliment, sizeof(compliment)/sizeof(*compliment))) {
    answer = playful ? selectLine<kCompliment>(pl, variant) : selectLine<kNeutralCompliment>(pl, variant);
  } else if (any(banter, sizeof(banter)/sizeof(*banter))) {
    answer = playful ? selectLine<kBanter>(pl, variant) : selectLine<kNeutralBanter>(pl, variant);
  } else if (any(presence, sizeof(presence)/sizeof(*presence))) {
    answer = playful ? selectLine<kPresence>(pl, variant) : selectLine<kNeutralPresence>(pl, variant);
  } else if (any(challenge, sizeof(challenge)/sizeof(*challenge))) {
    answer = playful ? selectLine<kChallenge>(pl, variant) : selectLine<kNeutralChallenge>(pl, variant);
  }
  return answer.length() > 0;
}
