#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <algorithm>
#include <cstdlib>
#include <initializer_list>
#include <cctype>

// A bounded integer calculator, not an expression evaluator. No network or AI.
// This state belongs to the device and survives conversation changes in RAM.
namespace number_commands {
constexpr int32_t kLimit = 1000000;
struct Memory { bool known = false; int32_t value = 0; };
enum class Result { NotHandled, Picked, Calculated, Remembered, NoNumber, BadRange, BadOperation };
struct Answer { Result result = Result::NotHandled; int32_t value = 0; };
using Random = uint32_t (*)();

inline std::vector<std::string> tokens(std::string text) {
  // The caller supplies normalized Polish accents. Preserve signed integers.
  for (size_t i = 0; i < text.size(); ++i) {
    unsigned char c = text[i];
    if (c == '\'') continue;
    if ((c == '-' || c == '+') && i + 1 < text.size() &&
        std::isdigit(static_cast<unsigned char>(text[i+1])) &&
        (i == 0 || std::isspace(static_cast<unsigned char>(text[i-1])))) continue;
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
    if (end > i) out.emplace_back(text.substr(i, end-i));
    i = end;
  }
  while (!out.empty() && (out.front()=="vivi" || out.front()=="hey" || out.front()=="please" || out.front()=="prosze" || out.front()=="now" || out.front()=="okay" || out.front()=="ok" || out.front()=="teraz")) out.erase(out.begin());
  while (!out.empty() && (out.back()=="vivi" || out.back()=="please" || out.back()=="prosze")) out.pop_back();
  return out;
}
inline bool is(const std::string& s, std::initializer_list<const char*> opts) {
  for (const char* o : opts) if (s == o) return true;
  return false;
}
inline bool contains(const std::vector<std::string>& t, const char* s) {
  return std::find(t.begin(), t.end(), s) != t.end();
}
inline bool integer(const std::string& s, int32_t& v) {
  static const char* en[] = {"zero","one","two","three","four","five","six","seven","eight","nine","ten","eleven","twelve","thirteen","fourteen","fifteen","sixteen","seventeen","eighteen","nineteen","twenty"};
  static const char* pl[] = {"zero","jeden","dwa","trzy","cztery","piec","szesc","siedem","osiem","dziewiec","dziesiec","jedenascie","dwanascie","trzynascie","czternascie","pietnascie","szesnascie","siedemnascie","osiemnascie","dziewietnascie","dwadziescia"};
  for (int32_t i=0;i<=20;++i) if (s==en[i] || s==pl[i]) { v=i; return true; }
  if (s=="hundred" || s=="sto") { v=100; return true; }
  if (s=="thousand" || s=="tysiac") { v=1000; return true; }
  if (s.empty()) return false;
  size_t i = (s[0]=='-' || s[0]=='+') ? 1 : 0;
  if (i==s.size() || s.size()>9) return false;
  int64_t n=0;
  for (;i<s.size();++i) { if (s[i]<'0' || s[i]>'9') return false; n=n*10+s[i]-'0'; if(n>kLimit) return false; }
  v=static_cast<int32_t>(s[0]=='-' ? -n : n); return true;
}
inline bool readInt(const std::vector<std::string>& t, size_t& pos, int32_t& v) {
  if (pos>=t.size()) return false;
  bool neg = is(t[pos],{"minus","negative"});
  if (neg) ++pos;
  if (pos>=t.size()) return false;
  // STT often spells the number rather than producing digits.
  static const char* tens[]={"twenty","thirty","forty","fifty","sixty","seventy","eighty","ninety"};
  int32_t n=0;
  bool found=false;
  for(size_t i=0;i<8;++i) if(t[pos]==tens[i]) { n=20+10*i; found=true; break; }
  if(found) {
    ++pos; int32_t unit=0;
    if(pos<t.size() && integer(t[pos],unit) && unit>0 && unit<10) { n+=unit; ++pos; }
  } else {
    if(!integer(t[pos],n)) return false;
    ++pos;
  }
  if(pos<t.size() && is(t[pos],{"hundred","thousand"}) && n>0 && n<=20) {
    n *= t[pos++]=="hundred" ? 100 : 1000;
  }
  v=neg ? -n : n;
  return v>=-kLimit && v<=kLimit;
}
inline uint32_t uniform(uint32_t span, Random rng) {
  const uint32_t threshold = (0U-span)%span;
  uint32_t value;
  do { value=rng(); } while(value<threshold);
  return value%span;
}
inline Answer handle(const std::string& input, Memory& memory, Random rng) {
  // Refuse ambiguous/long or explicitly negated requests rather than act on them.
  if(input.size()>300) return {};
  auto t=tokens(input);
  if(t.empty() || contains(t,"not") || contains(t,"dont") || contains(t,"nie")) return {};
  size_t p=0;
  if(t.size()>=2 && is(t[0],{"can","could","would","will"}) && t[1]=="you") p=2;
  else if(t.size()>=2 && t[0]=="i" && t[1]=="want") { p=2; if(p<t.size() && t[p]=="you") ++p; if(p<t.size() && t[p]=="to") ++p; }
  else if(t.size()>=2 && t[0]=="czy" && is(t[1],{"mozesz","moglabys"})) p=2;
  if(p>=t.size()) return {};
  const size_t start=p;
  // Explicit random-number requests. No LLM inference or hardcoded result.
  bool pick=is(t[p],{"pick","choose","select","generate","wybierz","wylosuj","losuj","random"});
  if (is(t[p],{"give","tell","podaj"})) pick=true;
  if (t[p]=="think" && p+1<t.size() && t[p+1]=="of") { pick=true; ++p; }
  if(pick) {
    ++p;
    if(p<t.size() && t[p]=="me") ++p;
    // "random number" starts directly with the noun after the first token.
    while(p<t.size() && is(t[p],{"a","an","any","one","some","the","random","arbitrary","whole","integer","whatever","dowolna","losowa","jakas","mi"})) ++p;
    if(p<t.size() && is(t[p],{"number","integer","liczbe","liczba","liczby"})) {
      ++p;
      if(p+1<t.size() && t[p]=="at" && t[p+1]=="random") p+=2;
      if(p+1<t.size() && t[p]=="you" && is(t[p+1],{"want","like"})) p+=2;
      if(p+1<t.size() && t[p]=="for" && t[p+1]=="me") p+=2;
      if(p<t.size() && t[p]=="randomly") ++p;
      int32_t lo=1, hi=100;
      if(p<t.size()) {
        if(!is(t[p++],{"between","from","od","pomiedzy","miedzy"}) || !readInt(t,p,lo) || p>=t.size() || !is(t[p++],{"and","to","do","a"}) || !readInt(t,p,hi) || p!=t.size() || lo>hi) return {Result::BadRange,0};
      }
      if(!rng) return {Result::BadRange,0};
      memory.value=lo+static_cast<int32_t>(uniform(static_cast<uint32_t>(hi-lo+1),rng));
      memory.known=true; return {Result::Picked,memory.value};
    }
  }
  p=start;
  if ((t.size()-p==2 && t[p]=="last" && t[p+1]=="number") ||
      (t[p]=="what" && contains(t,"number") && (contains(t,"pick") || contains(t,"choose") || contains(t,"picked"))) ||
      (t[p]=="jaka" && contains(t,"liczbe") && contains(t,"wybralas"))) {
    return memory.known ? Answer{Result::Remembered,memory.value} : Answer{Result::NoNumber,0};
  }
  // Narrow forms: add N [to that number], subtract N [from it], multiply
  // [it] by N, divide [it] by N. Never interpret a device setting as arithmetic.
  char op=0;
  if(is(t[p],{"add","plus","dodaj"})) op='+';
  if(is(t[p],{"subtract","minus","odejmij"})) op='-';
  if(is(t[p],{"multiply","times","pomnoz"})) op='*';
  if(is(t[p],{"divide","podziel"})) op='/';
  if(!op) return {};
  ++p;
  if(op=='*' || op=='/') {
    while(p<t.size() && is(t[p],{"it","that","the","number","this","ja","liczbe","te"})) ++p;
    if(p<t.size() && is(t[p],{"by","przez","razy"})) ++p;
  }
  int32_t operand=0;
  if(!readInt(t,p,operand)) return {};
  if(p<t.size()) {
    if(!is(t[p++],{"to","from","do","od"})) return {};
    if(p==t.size()) return {};
    bool ref=false;
    for(;p<t.size();++p) {
      if(is(t[p],{"it","that","this","the","your","last","previous","selected","chosen","number","result","answer","you","picked","chose","tej","tejze","liczby","niej","tego","wyniku"})) ref=true;
      else return {};
    }
    if(!ref) return {};
  }
  if(!memory.known) return {Result::NoNumber,0};
  int64_t value=memory.value;
  if(op=='+') value+=operand;
  else if(op=='-') value-=operand;
  else if(op=='*') value*=operand;
  else if(operand==0 || value%operand!=0) return {Result::BadOperation,0};
  else value/=operand;
  if(value<-kLimit || value>kLimit) return {Result::BadOperation,0};
  memory.value=static_cast<int32_t>(value);
  return {Result::Calculated,memory.value};
}
} // namespace number_commands
