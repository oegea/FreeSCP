//---------------------------------------------------------------------------
// rclonejson.h - the JSON that rclone's remote control speaks. Standard library only (tests/rclone_test.cpp).
//---------------------------------------------------------------------------
#ifndef RCLONEJSON_H
#define RCLONEJSON_H

#include <cstdint>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

namespace rclone {

class Json
{
public:
  enum Type { Null, Bool, Number, String, Array, Object };
  Json() = default;
  Json(bool v) : type_(Bool), text_(v ? "true" : "false") {}
  Json(int v) : type_(Number), text_(std::to_string(v)) {}
  Json(int64_t v) : type_(Number), text_(std::to_string(v)) {}
  Json(const char * v) : type_(String), text_(v) {}
  Json(const std::string & v) : type_(String), text_(v) {}
  static Json object() { Json j; j.type_ = Object; return j; }

  Type type() const { return type_; }
  bool isNull() const { return type_ == Null; }
  bool boolean(bool def = false) const { return type_ == Bool ? text_ == "true" : def; }
  std::string string(const std::string & def = std::string()) const { return type_ == String ? text_ : def; }
  // (numbers are kept as written: sizes above 2^53 stay exact)
  int64_t integer(int64_t def = 0) const
  {
    if (type_ != Number) return def;
    if (text_.find_first_of(".eE") == std::string::npos) return std::strtoll(text_.c_str(), nullptr, 10);
    const double d = std::strtod(text_.c_str(), nullptr);
    return d >= 9.2e18 ? INT64_MAX : d <= -9.2e18 ? INT64_MIN : static_cast<int64_t>(d);
  }
  // (not of a temporary: `for (x : call()["list"].items())` would walk through what is gone)
  const std::vector<Json> & items() const { return items_; }
  const std::map<std::string, Json> & members() const { return members_; }
  const Json & operator[](const std::string & key) const
  {
    static const Json none;
    const auto i = members_.find(key);
    return i == members_.end() ? none : i->second;
  }
  Json & set(const std::string & key, const Json & v) { type_ = Object; members_[key] = v; return *this; }
  Json & add(const Json & v) { type_ = Array; items_.push_back(v); return *this; }

  std::string dump() const
  {
    switch (type_)
    {
      case Null: return "null";
      case Bool: case Number: return text_;
      case String: return quote(text_);
      case Array: { std::string r = "["; for (const Json & j : items_) { if (r.size() > 1) r += ','; r += j.dump(); } return r + "]"; }
      default: { std::string r = "{"; for (const auto & m : members_) { if (r.size() > 1) r += ','; r += quote(m.first) + ":" + m.second.dump(); } return r + "}"; }
    }
  }

  // false: `text` is not one complete JSON value (an answer that was cut off, for example)
  static bool parse(const std::string & text, Json & result)
  {
    size_t i = 0; Json r;
    if (!value(text, i, r, 0)) return false;
    space(text, i);
    if (i != text.size()) return false;
    result = r;
    return true;
  }

private:
  Type type_ = Null;
  std::string text_;
  std::vector<Json> items_;
  std::map<std::string, Json> members_;

  static std::string quote(const std::string & s)
  {
    static const char hex[] = "0123456789abcdef";
    std::string r = "\"";
    for (const char ch : s)
    {
      const unsigned char c = static_cast<unsigned char>(ch);
      if (c == '"' || c == '\\') { r += '\\'; r += ch; }
      else if (c < 0x20) { r += "\\u00"; r += hex[c >> 4]; r += hex[c & 15]; }
      else r += ch;
    }
    return r + "\"";
  }
  static void space(const std::string & s, size_t & i) { while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r')) ++i; }
  static bool hex4(const std::string & s, size_t & i, unsigned & v)
  {
    if (i + 4 > s.size()) return false;
    v = 0;
    for (int k = 0; k < 4; ++k)
    {
      const char h = s[i++];
      if (h >= '0' && h <= '9') v = v * 16 + unsigned(h - '0');
      else if (h >= 'a' && h <= 'f') v = v * 16 + unsigned(h - 'a' + 10);
      else if (h >= 'A' && h <= 'F') v = v * 16 + unsigned(h - 'A' + 10);
      else return false;
    }
    return true;
  }
  static void utf8(std::string & r, unsigned c)
  {
    if (c < 0x80) r += char(c);
    else if (c < 0x800) { r += char(0xC0 | (c >> 6)); r += char(0x80 | (c & 63)); }
    else if (c < 0x10000) { r += char(0xE0 | (c >> 12)); r += char(0x80 | ((c >> 6) & 63)); r += char(0x80 | (c & 63)); }
    else { r += char(0xF0 | (c >> 18)); r += char(0x80 | ((c >> 12) & 63)); r += char(0x80 | ((c >> 6) & 63)); r += char(0x80 | (c & 63)); }
  }
  static bool text(const std::string & s, size_t & i, std::string & r)
  {
    if (i >= s.size() || s[i] != '"') return false;
    for (++i; i < s.size();)
    {
      const char c = s[i++];
      if (c == '"') return true;
      if (static_cast<unsigned char>(c) < 0x20) return false;
      if (c != '\\') { r += c; continue; }
      if (i >= s.size()) return false;
      const char e = s[i++];
      switch (e)
      {
        case '"': case '\\': case '/': r += e; break;
        case 'b': r += '\b'; break;
        case 'f': r += '\f'; break;
        case 'n': r += '\n'; break;
        case 'r': r += '\r'; break;
        case 't': r += '\t'; break;
        case 'u':
        {
          unsigned a = 0, b = 0;
          if (!hex4(s, i, a)) return false;
          if (a >= 0xD800 && a < 0xDC00)
          {
            size_t k = i + 2;
            if (i + 1 < s.size() && s[i] == '\\' && s[i + 1] == 'u' && hex4(s, k, b) && b >= 0xDC00 && b < 0xE000)
            { a = 0x10000 + ((a - 0xD800) << 10) + (b - 0xDC00); i = k; }
            else a = 0xFFFD;
          }
          else if (a >= 0xDC00 && a < 0xE000) a = 0xFFFD;
          utf8(r, a);
          break;
        }
        default: return false;
      }
    }
    return false;
  }
  static bool word(const std::string & s, size_t & i, const char * w)
  {
    const std::string x(w);
    if (s.compare(i, x.size(), x) != 0) return false;
    i += x.size();
    return true;
  }
  static bool value(const std::string & s, size_t & i, Json & r, int depth)
  {
    if (depth > 100) return false;
    space(s, i);
    if (i >= s.size()) return false;
    const char c = s[i];
    if (c == '"') { r.type_ = String; return text(s, i, r.text_); }
    if (c == '{')
    {
      r.type_ = Object;
      ++i; space(s, i);
      if (i < s.size() && s[i] == '}') { ++i; return true; }
      for (;;)
      {
        std::string key; Json v;
        space(s, i);
        if (!text(s, i, key)) return false;
        space(s, i);
        if (i >= s.size() || s[i++] != ':') return false;
        if (!value(s, i, v, depth + 1)) return false;
        r.members_[key] = v;
        space(s, i);
        if (i >= s.size()) return false;
        if (s[i] == '}') { ++i; return true; }
        if (s[i++] != ',') return false;
      }
    }
    if (c == '[')
    {
      r.type_ = Array;
      ++i; space(s, i);
      if (i < s.size() && s[i] == ']') { ++i; return true; }
      for (;;)
      {
        r.items_.emplace_back();
        if (!value(s, i, r.items_.back(), depth + 1)) return false;
        space(s, i);
        if (i >= s.size()) return false;
        if (s[i] == ']') { ++i; return true; }
        if (s[i++] != ',') return false;
      }
    }
    if (c == 't') { r = Json(true); return word(s, i, "true"); }
    if (c == 'f') { r = Json(false); return word(s, i, "false"); }
    if (c == 'n') { r = Json(); return word(s, i, "null"); }
    const size_t from = i;
    if (s[i] == '-') ++i;
    bool digits = false;
    while (i < s.size() && ((s[i] >= '0' && s[i] <= '9') || s[i] == '.' || s[i] == 'e' || s[i] == 'E' || s[i] == '+' || s[i] == '-'))
    { digits = digits || (s[i] >= '0' && s[i] <= '9'); ++i; }
    if (!digits) return false;
    r.type_ = Number; r.text_ = s.substr(from, i - from);
    return true;
  }
};

} // namespace rclone
#endif
