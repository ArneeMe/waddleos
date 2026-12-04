// The ZIM reader (src/apps/wiki/Zim.cpp) against a real ZIM file made with
// libzim, the library Kiwix makes Wikipedia's files with (make_zim.py).
#include <cassert>
#include <cstdio>
#include <string>

#include "apps/wiki/HtmlText.h"
#include "apps/wiki/Zim.h"

namespace sim {
std::string rootDir = ".";
}

int main(int argc, char** argv) {
  sim::rootDir = argc > 1 ? argv[1] : ".";
  zim::Archive a;
  if (!a.open("/test.zim")) {
    fprintf(stderr, "open: %s\n", a.why().c_str());
    return 1;
  }
  assert(a.articleCount() >= 3005);

  zim::Entry main;
  assert(a.mainPage(main) && main.title == "Forside");

  // Prefix search, also lower case and with æøå.
  auto hits = a.search("oslo", 5);
  assert(!hits.empty() && hits[0].title == "Oslo");
  hits = a.search("ørn", 5);
  assert(hits.size() == 1 && hits[0].title == "Ørnes");
  hits = a.search("Sted 01", 200);
  assert(hits.size() == 100);
  assert(a.search("Finnes ikke", 5).empty());

  std::string html;
  assert(a.content(hits[0], html, 1 << 20));
  assert(html.find("<h1>Sted 0100") != std::string::npos);

  // A redirect gives the article it points to.
  hits = a.search("Christiania", 1);
  assert(hits.size() == 1 && hits[0].redirect);
  assert(a.content(hits[0], html, 1 << 20) && html.find("hovedstad") != std::string::npos);

  // Two articles from different clusters, and back again.
  zim::Entry oslo;
  assert(a.find('C', "Oslo", oslo));
  for (int i = 0; i < 3; i++) {
    assert(a.content(a.search("Sted 2999", 1)[0], html, 1 << 20) && html.find("Sted 2999") != std::string::npos);
    assert(a.content(oslo, html, 1 << 20) && html.find("Grünerløkka") != std::string::npos);
  }
  // As text: no infobox, script or footnote mark; headings and points marked.
  const std::string text = wiki::htmlToText(html);
  printf("---\n%s\n---\n", text.c_str());
  assert(text.find("Oslo er Norges hovedstad og største by, med om lag 720 000 innbyggere.") == 0);
  assert(text.find("[1]") == std::string::npos && text.find("Fylke") == std::string::npos);
  assert(text.find("alert") == std::string::npos && text.find("<") == std::string::npos);
  assert(text.find("\n\n# Historie\n\nByen ble grunnlagt rundt år 1000 & het") != std::string::npos);
  assert(text.find("- Frogner\n- Grünerløkka") != std::string::npos);
  assert(wiki::htmlToText("<p>Ja.</p><h2>Referanser</h2><p>Nei.</p>") == "Ja.");
  assert(wiki::htmlToText("<p>&#229;&#xF8; &lt;x&gt;</p>") == "åø <x>");
  printf("zim ok: %u articles\n", a.articleCount());
  return 0;
}
