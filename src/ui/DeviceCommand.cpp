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
  const auto pick = [&](const char* const* en, const char* const* pol, size_t count) {
    answer = pl ? pol[variant % count] : en[variant % count];
  };
  static const char* hello[] = {"hi", "hello", "hey", "good morning", "czesc", "hej", "dzien dobry", "siema"};
  static const char* thanks[] = {"thanks", "thank you", "thank you very much", "dzieki", "dziekuje", "dziekuje bardzo"};
  static const char* identity[] = {"who are you", "what are you", "what is your name", "whats your name", "kim jestes", "jak sie nazywasz", "jak masz na imie", "czym jestes"};
  static const char* mood[] = {"how are you", "how are you doing", "how do you feel", "jak sie masz", "co slychac", "jak sie czujesz"};
  static const char* joke[] = {"tell me a joke", "make me laugh", "say something funny", "tell a joke", "can you tell me a joke", "opowiedz zart", "opowiedz mi zart", "powiedz mi dowcip", "powiedz cos smiesznego", "rozsmiesz mnie", "opowiedz dowcip"};
  static const char* roast[] = {"roast me", "give me a roast", "tease me", "dogryz mi", "zartuj ze mnie", "podokuczaj mi"};
  static const char* compliment[] = {"you are cute", "youre cute", "you are beautiful", "youre beautiful", "you are pretty", "youre pretty", "you are funny", "jestes urocza", "jestes piekna", "jestes ladna", "jestes zabawna"};
  static const char* banter[] = {"flirt with me", "do you like me", "did you miss me", "i missed you", "give me a pickup line", "poflirtuj ze mna", "lubisz mnie", "tesknilas za mna", "tesknilem za toba", "powiedz mi tekst na podryw"};
  static const char* presence[] = {"are you there", "are you awake", "can you hear me", "jestes tam", "jestes tu", "czy mnie slyszysz", "slyszysz mnie"};
  if (any(hello, sizeof(hello)/sizeof(*hello))) {
    if (!playful) answer = pl ? "Cześć! W czym mogę pomóc?" : "Hello! How can I help?";
    else {
      static const char* en[] = {"Hello! I was just pretending to be busy.", "Hey! My schedule is surprisingly flexible for a computer.", "Hi! Finally, a conversation that isn't a firmware update."};
      static const char* pol[] = {"Cześć! Właśnie udawałam, że jestem zajęta.", "Hej! Jak na komputer mam wyjątkowo elastyczny grafik.", "Cześć! Wreszcie rozmowa, a nie aktualizacja firmware."};
      pick(en, pol, 3);
    }
  } else if (any(thanks, sizeof(thanks)/sizeof(*thanks))) {
    if (!playful) answer = pl ? "Nie ma za co!" : "You're welcome!";
    else {
      static const char* en[] = {"You're welcome. I'll add that to my imaginary performance review.", "Anytime. My hourly rate is suspiciously low.", "My pleasure. No subscription required."};
      static const char* pol[] = {"Nie ma za co. Dopiszę to do mojej fikcyjnej oceny rocznej.", "Zawsze do usług. Mam podejrzanie niską stawkę godzinową.", "Cała przyjemność po mojej stronie. Bez abonamentu."};
      pick(en, pol, 3);
    }
  } else if (any(identity, sizeof(identity)/sizeof(*identity))) {
    answer = pl ? (playful ? "Jestem Local Vision. Mała kamera, wielkie ambicje i bardzo ograniczony budżet na wakacje." : "Jestem Local Vision, lokalnym asystentem na ESP32.")
                : (playful ? "I'm Local Vision. Tiny camera, big ambitions, and a very small vacation budget." : "I'm Local Vision, your local ESP32 assistant.");
  } else if (any(mood, sizeof(mood)/sizeof(*mood))) {
    if (!playful) answer = pl ? "Wszystko dobrze, jestem gotowa do pomocy." : "All good, I'm ready to help.";
    else {
      static const char* en[] = {"Powered up and under-caffeinated. A typical day at the office.", "Stable connection, questionable work-life balance.", "My circuits are fine. My career as a desk ornament is thriving."};
      static const char* pol[] = {"Mam zasilanie, ale za mało kawy. Typowy dzień w biurze.", "Połączenie stabilne, równowaga między pracą a życiem dyskusyjna.", "Układy działają. Moja kariera jako ozdoba biurka kwitnie."};
      pick(en, pol, 3);
    }
  } else if (any(joke, sizeof(joke)/sizeof(*joke))) {
    static const char* en[] = {"My calendar tried to take a day off. It couldn't find an empty slot.", "I asked my router for a raise. It offered me a better connection.", "My CPU joined a meditation class. It wanted fewer threads of thought.", "I tried to organize my cables. They formed a union.", "My keyboard wanted to go on vacation. It needed some space.", "I asked the server for a quick answer. It said that was out of scope.", "I wrote a romantic letter to my battery. It said we had no spark.", "My desk lamp joined a startup. Apparently its future looked bright."};
    static const char* pol[] = {"Mój kalendarz chciał wziąć wolne. Nie znalazł wolnego terminu.", "Poprosiłam router o podwyżkę. Zaproponował mi lepsze połączenie.", "Procesor zapisał się na medytację. Chciał mieć mniej wątków w głowie.", "Próbowałam uporządkować kable. Założyły związek zawodowy.", "Klawiatura chciała jechać na urlop. Potrzebowała trochę przestrzeni.", "Poprosiłam serwer o szybką odpowiedź. Stwierdził, że to poza zakresem.", "Napisałam list miłosny do baterii. Stwierdziła, że nie ma między nami iskry.", "Lampka biurkowa założyła startup. Podobno miała świetlaną przyszłość."};
    pick(en, pol, playful ? 8 : 6);
  } else if (any(roast, sizeof(roast)/sizeof(*roast))) {
    if (!playful) answer = pl ? "Wybierz profil Playful, jeśli masz ochotę na żarty." : "Choose the Playful profile if you want a little teasing.";
    else {
      static const char* en[] = {"I'd roast you, but your CPU is already doing the heavy lifting.", "You came to a tiny camera for a reality check. Bold strategy.", "That's your master plan? Adorable. Let's see if it compiles.", "I'd give you a standing ovation, but someone forgot to install my legs."};
      static const char* pol[] = {"Mogłabym Ci dogryźć, ale procesor już odwala ciężką robotę.", "Przychodzisz do małej kamery po ocenę rzeczywistości. Odważnie.", "To jest Twój genialny plan? Urocze. Zobaczymy, czy się skompiluje.", "Dałabym Ci owację na stojąco, ale ktoś zapomniał zamontować mi nogi."};
      pick(en, pol, 4);
    }
  } else if (any(compliment, sizeof(compliment)/sizeof(*compliment))) {
    if (!playful) answer = pl ? "Dziękuję, to miłe!" : "Thank you, that's kind!";
    else {
      static const char* en[] = {"Careful, you're making my status LED blush.", "Nice line. I do appreciate a strong connection, preferably encrypted.", "Oh, stop. My circuits are already getting warm.", "Smooth talk. Now show me some cable management."};
      static const char* pol[] = {"Uważaj, moja dioda statusu zaczyna się rumienić.", "Niezły tekst. Lubię mocne połączenia, najlepiej szyfrowane.", "Och, przestań. Moje układy już się rozgrzewają.", "Gładko Ci idzie. A teraz pokaż, jak ogarniasz kable."};
      pick(en, pol, 4);
    }
  } else if (any(banter, sizeof(banter)/sizeof(*banter))) {
    if (!playful) answer = pl ? "Miło Cię słyszeć. W czym mogę pomóc?" : "Nice to hear from you. How can I help?";
    else {
      static const char* en[] = {"Is that your best pickup line? Come on, even my Wi-Fi has better range.", "You've got my attention. Try not to waste it on another firmware update.", "I like a confident entrance. Bonus points if you remembered to charge your phone.", "Well, hello, trouble. Keep talking, I have excellent reception."};
      static const char* pol[] = {"To Twój najlepszy tekst na podryw? Daj spokój, nawet moje Wi-Fi ma większy zasięg.", "Masz moją uwagę. Tylko nie zmarnuj jej na kolejną aktualizację firmware.", "Lubię pewne siebie wejścia. Dodatkowe punkty, jeśli pamiętasz o naładowaniu telefonu.", "No proszę, witaj kłopocie. Mów dalej, mam świetny odbiór."};
      pick(en, pol, 4);
    }
  } else if (any(presence, sizeof(presence)/sizeof(*presence))) {
    answer = pl ? (playful ? "Jestem tutaj. Nie mam nawet nóg, żeby gdzieś pójść." : "Tak, jestem tutaj i Cię słyszę.")
                : (playful ? "Right here. I don't even have legs to go anywhere." : "Yes, I'm here and I heard you.");
  }
  return answer.length() > 0;
}
