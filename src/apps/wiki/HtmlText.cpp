#include "HtmlText.h"

#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace wiki {

namespace {

// Tags whose content is left out entirely.
bool skipped(const std::string& name, const std::string& attrs) {
  static const char* const ALWAYS[] = {"head", "script", "style", "table", "h1", "figure", "math", "svg", "noscript"};
  for (const char* t : ALWAYS) {
    if (name == t) return true;
  }
  static const char* const CLASSES[] = {"reference", "mw-editsection", "navbox", "noprint", "metadata", "thumb"};
  const size_t at = attrs.find("class=");
  if (at == std::string::npos) return false;
  for (const char* c : CLASSES) {
    if (attrs.find(c, at) != std::string::npos) return true;
  }
  return false;
}

bool block(const std::string& name) {
  static const char* const BLOCKS[] = {"p",  "div", "li",         "ul",      "ol",      "br",   "tr",
                                       "dt", "dd",  "blockquote", "section", "details", "summary", "h2",
                                       "h3", "h4",  "h5",         "h6",      "dl",      "pre"};
  for (const char* t : BLOCKS) {
    if (name == t) return true;
  }
  return false;
}

bool endSection(const std::string& heading) {
  static const char* const ENDS[] = {"Referanser", "Eksterne lenker", "Litteratur", "Kilder", "Noter", "Fotnoter"};
  for (const char* e : ENDS) {
    if (heading == e) return true;
  }
  return false;
}

void appendUtf8(std::string& out, const unsigned long cp) {
  if (cp < 0x80) {
    out += char(cp);
  } else if (cp < 0x800) {
    out += char(0xC0 | (cp >> 6));
    out += char(0x80 | (cp & 0x3F));
  } else if (cp < 0x10000) {
    out += char(0xE0 | (cp >> 12));
    out += char(0x80 | ((cp >> 6) & 0x3F));
    out += char(0x80 | (cp & 0x3F));
  } else {
    out += char(0xF0 | (cp >> 18));
    out += char(0x80 | ((cp >> 12) & 0x3F));
    out += char(0x80 | ((cp >> 6) & 0x3F));
    out += char(0x80 | (cp & 0x3F));
  }
}

// "&amp;" -> "&", "&#229;" -> "å", "&nbsp;" -> " ".
size_t entity(const std::string& html, const size_t at, std::string& out) {
  const size_t end = html.find(';', at);
  if (end == std::string::npos || end - at > 10) {
    out += '&';
    return at + 1;
  }
  const std::string name = html.substr(at + 1, end - at - 1);
  if (!name.empty() && name[0] == '#') {
    const bool hex = name.size() > 1 && (name[1] == 'x' || name[1] == 'X');
    appendUtf8(out, strtoul(name.c_str() + (hex ? 2 : 1), nullptr, hex ? 16 : 10));
  } else if (name == "amp") {
    out += '&';
  } else if (name == "lt") {
    out += '<';
  } else if (name == "gt") {
    out += '>';
  } else if (name == "quot") {
    out += '"';
  } else if (name == "apos") {
    out += '\'';
  } else if (name == "nbsp") {
    out += ' ';
  } else if (name == "ndash") {
    out += "–";
  } else if (name == "mdash") {
    out += "—";
  } else {
    out += html.substr(at, end - at + 1);
  }
  return end + 1;
}

}  // namespace

std::string htmlToText(const std::string& html) {
  std::string out;
  out.reserve(html.size() / 3);
  std::string skipTag;  // inside a left-out element: its name and depth
  int skipDepth = 0;
  bool space = false;     // a space is due before the next word
  bool heading = false;   // inside h2-h6
  size_t headingStart = 0;
  bool inItem = false;  // the last paragraph is a list item: the next item follows on the next line
  const auto newParagraph = [&](const char* prefix) {
    while (!out.empty() && out.back() == ' ') out.pop_back();
    const bool item = strcmp(prefix, "- ") == 0;
    if (!out.empty()) {
      const int want = item && inItem ? 1 : 2;
      int have = 0;
      for (size_t k = out.size(); k > 0 && out[k - 1] == '\n'; k--) have++;
      for (; have < want; have++) out += '\n';
    }
    out += prefix;
    inItem = item;
    space = false;
  };

  size_t i = 0;
  while (i < html.size()) {
    const char c = html[i];
    if (c == '<') {
      if (html.compare(i, 4, "<!--") == 0) {
        const size_t end = html.find("-->", i);
        i = end == std::string::npos ? html.size() : end + 3;
        continue;
      }
      const size_t end = html.find('>', i);
      if (end == std::string::npos) break;
      const bool closing = html[i + 1] == '/';
      size_t n = i + (closing ? 2 : 1);
      size_t nameEnd = n;
      while (nameEnd < end && html[nameEnd] != ' ' && html[nameEnd] != '/' && html[nameEnd] != '\n') nameEnd++;
      std::string name = html.substr(n, nameEnd - n);
      for (char& ch : name) ch = char(tolower(uint8_t(ch)));
      const std::string attrs = html.substr(nameEnd, end - nameEnd);
      const bool selfClosing = end > i && html[end - 1] == '/';
      i = end + 1;

      if (!skipTag.empty()) {
        if (name == skipTag) {
          if (closing) {
            if (--skipDepth == 0) skipTag.clear();
          } else if (!selfClosing) {
            skipDepth++;
          }
        }
        continue;
      }
      if (!closing && !selfClosing && name != "br" && skipped(name, attrs)) {
        skipTag = name;
        skipDepth = 1;
        continue;
      }
      if (name.size() == 2 && name[0] == 'h' && name[1] >= '2' && name[1] <= '6') {
        if (!closing) {
          newParagraph("# ");
          heading = true;
          headingStart = out.size();
        } else if (heading) {
          heading = false;
          std::string text = out.substr(headingStart);
          while (!text.empty() && text.back() == ' ') text.pop_back();
          if (endSection(text)) {
            out.erase(headingStart >= 2 ? headingStart - 2 : 0);
            break;
          }
          newParagraph("");
        }
        continue;
      }
      if (name == "li" && !closing) {
        newParagraph("- ");
      } else if (name == "br") {
        while (!out.empty() && out.back() == ' ') out.pop_back();
        out += '\n';
        space = false;
      } else if ((name == "ul" || name == "ol" || name == "dl") && closing) {
        inItem = false;  // what follows the list gets a blank line before it
      } else if (block(name) && !(inItem && (name == "li" || name == "ul" || name == "ol" || name == "p"))) {
        if (!out.empty() && out.back() != '\n') newParagraph("");
      }
      continue;
    }
    if (!skipTag.empty()) {
      i++;
      continue;
    }
    if (c == ' ' || c == '\n' || c == '\t' || c == '\r') {
      space = true;
      i++;
      continue;
    }
    if (space && !out.empty() && out.back() != '\n' && out.back() != ' ') out += ' ';
    space = false;
    if (c == '&') {
      i = entity(html, i, out);
    } else {
      out += c;
      i++;
    }
  }
  // Tidy: no blank lines at the ends, at most one blank line between paragraphs.
  std::string tidy;
  tidy.reserve(out.size());
  int newlines = 0;
  for (const char ch : out) {
    if (ch == '\n') {
      if (++newlines > 2 || tidy.empty()) continue;
    } else {
      newlines = 0;
    }
    tidy += ch;
  }
  while (!tidy.empty() && (tidy.back() == '\n' || tidy.back() == ' ')) tidy.pop_back();
  return tidy;
}

}  // namespace wiki
