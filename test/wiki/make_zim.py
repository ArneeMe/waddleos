"""Makes test.zim for zim_test.cpp with libzim (pip install libzim), like Kiwix's files."""
import random
import sys

from libzim.writer import Creator, Hint, Item, StringProvider


class Page(Item):
    def __init__(self, path, title, html):
        super().__init__()
        self.p, self.t, self.h = path, title, html

    def get_path(self):
        return self.p

    def get_title(self):
        return self.t

    def get_mimetype(self):
        return "text/html"

    def get_contentprovider(self):
        return StringProvider(self.h)

    def get_hints(self):
        return {Hint.FRONT_ARTICLE: True}


def page(title, body):
    return (f'<!DOCTYPE html><html><head><meta charset="utf-8"><title>{title}</title>'
            f"<style>p{{margin:0}}</style></head><body><h1>{title}</h1>{body}</body></html>")


with Creator(sys.argv[1]).config_indexing(False, "nb").config_clustersize(256 * 1024) as c:
    c.set_mainpath("Forside")
    for k, v in {"Title": "Test", "Language": "nob", "Creator": "test", "Publisher": "test",
                 "Date": "2026-12-04", "Description": "test", "Name": "wikipedia_nb_test"}.items():
        c.add_metadata(k, v)
    c.add_item(Page("Forside", "Forside", page("Forside", "<p>Velkommen.</p>")))
    c.add_item(Page("Oslo", "Oslo", page("Oslo", (
        '<p><b>Oslo</b> er Norges hovedstad og største by, med om lag 720&nbsp;000 innbyggere.'
        '<sup class="reference"><a href="#c1">[1]</a></sup></p>'
        '<table class="infobox"><tr><th>Fylke</th><td>Oslo</td></tr></table>'
        "<h2>Historie</h2><p>Byen ble grunnlagt rundt år 1000 &amp; het Christiania fra 1624 til 1925.</p>"
        "<h2>Bydeler</h2><ul><li>Frogner</li><li>Grünerløkka</li><li>Søndre Nordstrand</li></ul>"
        '<script>alert(1)</script><p>Se også <a href="Akershus">Akershus</a>.</p>'))))
    c.add_item(Page("Akershus", "Akershus", page("Akershus", "<p>Akershus er et fylke som omgir Oslo.</p>")))
    c.add_item(Page("Ørnes", "Ørnes", page("Ørnes", "<p>Ørnes er et tettsted i Meløy.</p>")))
    c.add_redirection("Christiania", "Christiania", "Oslo", {Hint.FRONT_ARTICLE: True})
    random.seed(1)
    words = "fjell elv skog by bygd hav dal vann øy fjord bre".split()
    for i in range(3000):
        t = f"Sted {i:04d} {random.choice(words)}"
        body = "".join(f"<p>{' '.join(random.choice(words) for _ in range(60))}.</p>" for _ in range(8))
        c.add_item(Page(t.replace(" ", "_"), t, page(t, body)))
