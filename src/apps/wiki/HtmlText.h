#pragma once

// A Wikipedia article's HTML as plain text for the e-ink screen: paragraphs
// separated by a blank line, "# " before headings and "- " before list items.
// Left out: the head, scripts, styles, tables (infoboxes), footnote marks, the
// title (shown in the header), and everything from "Referanser" or "Eksterne
// lenker" on.

#include <string>

namespace wiki {

std::string htmlToText(const std::string& html);

}  // namespace wiki
