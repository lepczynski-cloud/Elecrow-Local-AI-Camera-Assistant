#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <initializer_list>
#include <string>
#include <vector>

// A bounded integer calculator, not an expression evaluator. No network or AI.
// This state belongs to the device and survives conversation changes in RAM.
namespace number_commands {
constexpr int32_t kLimit = 1000000;
struct Memory { bool known = false; int32_t value = 0; };
enum class Result { NotHandled, Picked, Calculated, Remembered, NoNumber, BadRange, BadOperation };
struct Answer { Result result = Result::NotHandled; int32_t value = 0; };
using Random = uint32_t (*)();

inline std::vector<std::string> tokens(std::string text) {
  // Preserve signed integers while normalizing English commands.
  for (size_t i = 0; i < text.size(); ++i) {
    const unsigned char c = static_cast<unsigned char>(text[i]);
    if (text[i] == '\'') continue;
    if ((text[i] == '-' || text[i] == '+') && i + 1 < text.size() &&
        std::isdigit(static_cast<unsigned char>(text[i + 1])) &&
        (i == 0 || std::isspace(static_cast<unsigned char>(text[i - 1])))) continue;
    if (!std::isalnum(c)) text[i] = ' ';
    else text[i] = static_cast<char>(std::tolower(c));
  }
  text.erase(std::remove(text.begin(), text.end(), '\''), text.end());
  std::vector<std::string> out;
  size_t i = 0;
  while (i < text.size()) {
    while (i < text.size() && text[i] == ' ') ++i;
    size_t end = text.find(' ', i);
    if (end == std::string::npos) end = text.size();
    if (end > i) out.emplace_back(text.substr(i, end - i));
    i = end;
  }
  while (!out.empty() &&
         (out.front() == "vivi" || out.front() == "vivy" || out.front() == "vv" ||
          out.front() == "bb" || out.front() == "baby" || out.front() == "hey" ||
          out.front() == "please" || out.front() == "now" ||
          out.front() == "okay" || out.front() == "ok" || out.front() == "then" ||
          out.front() == "and" || out.front() == "so" || out.front() == "well" ||
          out.front() == "i")) {
    out.erase(out.begin());
  }
  while (!out.empty() &&
         (out.back() == "vivi" || out.back() == "please" ||
          out.back() == "now" || out.back() == "thanks")) {
    out.pop_back();
  }
  return out;
}

inline bool is(const std::string& s, std::initializer_list<const char*> opts) {
  for (const char* o : opts) if (s == o) return true;
  return false;
}

inline bool contains(const std::vector<std::string>& t, const char* s) {
  return std::find(t.begin(), t.end(), s) != t.end();
}

inline bool containsAny(const std::vector<std::string>& t,
                        std::initializer_list<const char*> values) {
  for (const char* value : values) if (contains(t, value)) return true;
  return false;
}

inline bool integer(const std::string& s, int32_t& v) {
  static const char* en[] = {"zero","one","two","three","four","five","six","seven","eight","nine","ten","eleven","twelve","thirteen","fourteen","fifteen","sixteen","seventeen","eighteen","nineteen","twenty"};
  for (int32_t i = 0; i <= 20; ++i) if (s == en[i]) { v = i; return true; }
  if (s == "hundred") { v = 100; return true; }
  if (s == "thousand") { v = 1000; return true; }
  if (s.empty()) return false;
  size_t i = (s[0] == '-' || s[0] == '+') ? 1 : 0;
  if (i == s.size() || s.size() > 9) return false;
  int64_t n = 0;
  for (; i < s.size(); ++i) {
    if (s[i] < '0' || s[i] > '9') return false;
    n = n * 10 + s[i] - '0';
    if (n > kLimit) return false;
  }
  v = static_cast<int32_t>(s[0] == '-' ? -n : n);
  return true;
}

inline bool readInt(const std::vector<std::string>& t, size_t& pos, int32_t& v) {
  if (pos >= t.size()) return false;
  bool neg = is(t[pos], {"minus","negative"});
  if (neg) ++pos;
  if (pos >= t.size()) return false;

  static const char* enTens[] = {"twenty","thirty","forty","fifty","sixty","seventy","eighty","ninety"};
  int32_t n = 0;
  bool found = false;
  for (size_t i = 0; i < 8; ++i) {
    if (t[pos] == enTens[i]) {
      n = 20 + static_cast<int32_t>(10 * i);
      found = true;
      break;
    }
  }
  if (found) {
    ++pos;
    int32_t unit = 0;
    if (pos < t.size() && integer(t[pos], unit) && unit > 0 && unit < 10) {
      n += unit;
      ++pos;
    }
  } else {
    if (!integer(t[pos], n)) return false;
    ++pos;
  }
  if (pos < t.size() && is(t[pos], {"hundred", "thousand"}) && n > 0 && n <= 20) {
    n *= t[pos++] == "hundred" ? 100 : 1000;
  }
  v = neg ? -n : n;
  return v >= -kLimit && v <= kLimit;
}

inline uint32_t uniform(uint32_t span, Random rng) {
  const uint32_t threshold = (0U - span) % span;
  uint32_t value;
  do { value = rng(); } while (value < threshold);
  return value % span;
}

inline bool referenceWord(const std::string& s) {
  return is(s, {"it","that","this","the","your","my","our","last","previous","selected","chosen","number","result","answer","one","value","you","picked","pick","chose","choose","just","before","earlier","current","same","again","to"});
}

inline bool trailingFiller(const std::string& s) {
  return is(s, {"please","now","more","again","for","me","at","random","randomly","any","whatever","you","like","want"});
}

inline bool deviceWordPresent(const std::vector<std::string>& t) {
  return containsAny(t, {"volume","speaker","sound","brightness","screen","display","light","led","rgb"});
}

struct Operation {
  char op = 0;
  size_t pos = 0;
  size_t width = 1;
  int32_t fixedOperand = 0;
  bool fuzzyAdd = false;
};

inline Operation findOperation(const std::vector<std::string>& t, size_t start) {
  Operation found;
  const size_t limit = std::min(t.size(), start + 10U);
  for (size_t i = start; i < limit; ++i) {
    const std::string& w = t[i];
    if (is(w, {"add","plus"})) return {'+', i, 1, 0, false};
    if (is(w, {"ad","at"})) return {'+', i, 1, 0, true};
    if (is(w, {"subtract","substract","minus","deduct"})) return {'-', i, 1, 0, false};
    if (w == "take" && i + 1 < t.size() && t[i + 1] == "away") return {'-', i, 2, 0, false};
    if (w == "take" && i + 2 < t.size()) {
      size_t probe = i + 1U;
      int32_t amount = 0;
      if (readInt(t, probe, amount) && probe < t.size() &&
          is(t[probe], {"away","off","from"})) return {'-', i, 1, 0, false};
    }
    if (is(w, {"increase"})) return {'+', i, 1, 0, false};
    if (is(w, {"decrease"})) return {'-', i, 1, 0, false};
    if (is(w, {"multiply","times"})) return {'*', i, 1, 0, false};
    if (is(w, {"double"})) return {'*', i, 1, 2, false};
    if (is(w, {"triple"})) return {'*', i, 1, 3, false};
    if (is(w, {"divide"})) return {'/', i, 1, 0, false};
    if (is(w, {"halve","half"})) return {'/', i, 1, 2, false};
  }
  return found;
}

inline bool explicitReferenceAfter(const std::vector<std::string>& t, size_t pos) {
  for (; pos < t.size(); ++pos) if (referenceWord(t[pos])) return true;
  return false;
}

inline Answer handle(const std::string& input, Memory& memory, Random rng) {
  // Refuse ambiguous/long or explicitly negated requests rather than act on them.
  if (input.size() > 300) return {};
  auto t = tokens(input);
  if (t.empty() || containsAny(t, {"not","dont","never"})) return {};

  size_t start = 0;
  if (t.size() >= 2 && is(t[0], {"can","could","would","will"}) && t[1] == "you") start = 2;
  else if (t.size() >= 2 && t[0] == "i" && t[1] == "want") {
    start = 2;
    if (start < t.size() && t[start] == "you") ++start;
    if (start < t.size() && t[start] == "to") ++start;
  }
  while (start < t.size() && is(t[start], {"please","now","then","and","i"})) ++start;
  if (start >= t.size()) return {};

  // Ask for the remembered number without invoking a language model.
  if ((t.size() - start == 2 && t[start] == "last" && t[start + 1] == "number") ||
      (t[start] == "what" && contains(t, "number") && containsAny(t, {"pick","picked","choose","chose","selected"})) ||
      (t[start] == "which" && contains(t, "number") && containsAny(t, {"pick","picked","choose","chose"}))) {
    return memory.known ? Answer{Result::Remembered, memory.value} : Answer{Result::NoNumber, 0};
  }

  const Operation operation = findOperation(t, start);
  const bool deviceContext = deviceWordPresent(t);
  if (operation.op != 0 && !deviceContext) {
    if (!memory.known) return {Result::NoNumber, 0};
    size_t p = operation.pos + operation.width;
    int32_t operand = operation.fixedOperand;

    // "increase it by three", "multiply that number by two" and similar.
    if (operand == 0) {
      while (p < t.size() && (referenceWord(t[p]) || is(t[p], {"a","an","another","the","value"}))) ++p;
      if (p < t.size() && is(t[p], {"by","o"})) ++p;
      while (p < t.size() && is(t[p], {"a","an","another","the"})) ++p;
      if (!readInt(t, p, operand)) return {Result::BadOperation, 0};
    }

    bool referenceSeen = false;
    for (size_t i = start; i < operation.pos; ++i) {
      if (referenceWord(t[i])) referenceSeen = true;
    }
    // Do not reinterpret a general expression such as "what is three plus
    // two" as an operation on a previously picked number. A delayed operator
    // is accepted only when the prefix explicitly refers to remembered state.
    if (operation.pos > start && !referenceSeen) return {};
    while (p < t.size()) {
      if (is(t[p], {"to","from","away","off","by","do","o","and","then","more"})) {
        ++p;
        continue;
      }
      if (referenceWord(t[p]) || trailingFiller(t[p])) {
        if (referenceWord(t[p])) referenceSeen = true;
        ++p;
        continue;
      }
      return {Result::BadOperation, 0};
    }
    if (operation.fuzzyAdd && !referenceSeen && !explicitReferenceAfter(t, operation.pos + 1U)) {
      return {Result::BadOperation, 0};
    }

    int64_t value = memory.value;
    if (operation.op == '+') value += operand;
    else if (operation.op == '-') value -= operand;
    else if (operation.op == '*') value *= operand;
    else if (operand == 0 || value % operand != 0) return {Result::BadOperation, 0};
    else value /= operand;
    if (value < -kLimit || value > kLimit) return {Result::BadOperation, 0};
    memory.value = static_cast<int32_t>(value);
    return {Result::Calculated, memory.value};
  }

  // Explicit random-number requests. The parser accepts harmless STT filler,
  // but a range must still be a clear bounded integer range.
  const bool numberNoun = containsAny(t, {"number","integer"});
  const bool randomWord = containsAny(t, {"random","randomly","arbitrary"});
  const bool pickVerb = containsAny(t, {"pick","choose","select","generate","draw","roll","give","tell","take","think"});
  if (numberNoun && (pickVerb || randomWord)) {
    int32_t lo = 1, hi = 100;
    size_t range = t.size();
    bool upperOnly = false;
    for (size_t i = start; i < t.size(); ++i) {
      if (is(t[i], {"between","from"})) { range = i + 1U; break; }
      if (t[i] == "up" && i + 1U < t.size() && t[i + 1U] == "to") {
        range = i + 2U;
        lo = 1;
        upperOnly = true;
        break;
      }
    }
    if (range == t.size()) {
      // Also accept "number 1 to 10" after the noun.
      for (size_t i = start; i + 2U < t.size(); ++i) {
        int32_t candidate = 0;
        size_t probe = i;
        if (readInt(t, probe, candidate) && probe < t.size() && is(t[probe], {"and","to","do","a"})) {
          range = i;
          break;
        }
      }
    }
    if (range < t.size()) {
      size_t p = range;
      if (upperOnly) {
        if (!readInt(t, p, hi) || lo > hi) return {Result::BadRange, 0};
      } else if (!readInt(t, p, lo) || p >= t.size() || !is(t[p++], {"and","to","do","a"}) ||
                 !readInt(t, p, hi) || lo > hi) {
        return {Result::BadRange, 0};
      }
      while (p < t.size() && (trailingFiller(t[p]) || referenceWord(t[p]))) ++p;
      if (p != t.size()) return {Result::BadRange, 0};
    }
    if (!rng || lo < -kLimit || hi > kLimit) return {Result::BadRange, 0};
    const int64_t span64 = static_cast<int64_t>(hi) - static_cast<int64_t>(lo) + 1;
    if (span64 <= 0 || span64 > static_cast<int64_t>(UINT32_MAX)) return {Result::BadRange, 0};
    memory.value = lo + static_cast<int32_t>(uniform(static_cast<uint32_t>(span64), rng));
    memory.known = true;
    return {Result::Picked, memory.value};
  }

  // If the utterance clearly contains arithmetic vocabulary but did not fit a
  // safe form, keep it local and ask for a clearer command instead of letting
  // an LLM invent or forget the remembered number.
  if (operation.op != 0 && !deviceContext)
    return {memory.known ? Result::BadOperation : Result::NoNumber, 0};
  return {};
}
}  // namespace number_commands
