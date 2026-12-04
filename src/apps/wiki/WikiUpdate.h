#pragma once

// The newest Norwegian Wikipedia from Kiwix, fetched when Arne asks (Wikipedia
// → "Se etter ny utgave"): nothing is fetched by itself. Kiwix makes a new
// wikipedia_no_all_nopic_YYYY-MM.zim now and then; the file is several GB, so
// it comes in pieces into /Wiki/<name>.part and carries on where it stopped,
// also after a restart. When it is whole it replaces the older file.

#include <cstddef>
#include <string>

namespace wiki {

constexpr const char* KIWIX_DIR = "https://download.kiwix.org/zim/wikipedia/";
// Norwegian bokmål lives at no.wikipedia.org; Kiwix's file may say no or nb.
constexpr const char* NAME_PREFIXES[] = {"wikipedia_no_all_nopic_", "wikipedia_nb_all_nopic_"};
constexpr size_t PREFIX_LENGTH = 23;

// The newest file name at Kiwix ("wikipedia_nb_all_nopic_2026-11.zim").
bool latestName(std::string& name, std::string& err);
// "2026-11" from a file name, or "".
std::string edition(const std::string& name);

// One piece more of name into /Wiki/<name>.part. done when the file is whole
// and in place (older editions removed).
bool downloadPiece(const std::string& name, size_t& held, size_t& total, bool& done, std::string& err);
// How much of name is in /Wiki/<name>.part, 0 when nothing.
size_t partSize(const std::string& name);

}  // namespace wiki
