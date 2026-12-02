// Music360: LRC, TTML y elección de fuentes de letras, sin red.
#define LOG(...) ((void)0)
#include <cassert>
#include <cstdio>
#include "lyrics.hpp"

int main() {
  auto lines = lyrics::parseLrc("[ar:Alguien]\n[00:12.50]Uno\r\n[00:05.00][01:00.25]Coro\nsin marca\n[00:20.00]\n");
  assert(lines.size() == 4);
  assert(lines[0].at == 5.0 && lines[0].text == "Coro");
  assert(lines[1].at == 12.5 && lines[1].text == "Uno");
  assert(lines[2].text.empty() && lines[3].at == 60.25);
  assert(lyrics::current(lines, 1) == -1 && lyrics::current(lines, 5) == 0 && lyrics::current(lines, 13) == 1 && lyrics::current(lines, 999) == 3);

  // LRC mejorado: una marca por palabra
  auto rich = lyrics::parseLrc("[00:01.00]<00:01.00>Hola <00:01.50>mundo<00:02.00>");
  assert(rich.size() == 1 && rich[0].syl.size() == 2 && rich[0].text == "Hola mundo");
  assert(rich[0].syl[0].end == 1.5 && rich[0].syl[1].text == "mundo");

  assert(lyrics::clock("3:49.387") > 229.38 && lyrics::clock("6.752") == 6.752 && lyrics::clock("1:00:00") == 3600 && lyrics::clock("2.5s") == 2.5 && lyrics::clock("x") < 0);

  // TTML: sílabas, coro de fondo omitido, segundo cantante a la derecha, entidades
  bool word = false;
  auto t = lyrics::parseTtml(R"(<tt><body><div><p begin="11.884" end="15.941" ttm:agent="v1"><span begin="11.884" end="13.237">Ti-</span><span begin="13.237" end="13.570">ri,</span> <span begin="13.570" end="14.617">no &amp; s&#39;í</span><span ttm:role="x-bg"><span begin="14" end="15">(fondo)</span></span></p><p begin="1:00.000" end="1:02.000" ttm:agent="v2">Solo texto</p></div></body></tt>)", word);
  assert(word && t.size() == 2);
  assert(t[0].syl.size() == 3 && t[0].text == "Ti-ri, no & s'í" && t[0].syl[1].text == "ri, " && !t[0].right);
  assert(t[1].at == 60 && t[1].syl.empty() && t[1].text == "Solo texto" && t[1].right);

  // Elección: Better Lyrics por sílaba = puesto 1; Unison en LRC por palabra = 5; LRCLIB por línea = 12
  auto bl = lyrics::betterLyrics(R"({"ttml":"<tt><body><p begin=\"1\" end=\"2\"><span begin=\"1\" end=\"2\">Ay</span></p></body></tt>"})");
  assert(bl.synced && bl.rank == 1 && bl.source == "Better Lyrics");
  auto un = lyrics::unison(R"({"data":{"format":"lrc","syncType":"richsync","lyrics":"[00:01.00]<00:01.00>a <00:01.20>b"}})");
  assert(un.synced && un.rank == 5);
  assert(lyrics::unison(R"({"data":{"format":"plain","lyrics":"texto"}})").plainSource == "Unison");
  assert(lyrics::unison("no es json").rank == 99);

  assert(lyrics::cleanTitle("Hips Don't Lie (con Wyclef Jean) [Official Video]") == "Hips Don't Lie");
  assert(lyrics::mainArtist("KAROL G y Shakira") == "KAROL G" && lyrics::mainArtist("Shakira") == "Shakira");
  assert(lyrics::cleanTitle("Luis Fonsi - Despacito ft. Daddy Yankee", "Luis Fonsi") == "Despacito");
  assert(lyrics::cleanTitle("Despacito - Remix", "Luis Fonsi") == "Despacito");

  const char* body = R"([
    {"duration":240,"plainLyrics":"lejos","syncedLyrics":"[00:01.00]lejos"},
    {"duration":201,"plainLyrics":"solo texto","syncedLyrics":null},
    {"duration":199,"plainLyrics":"cerca","syncedLyrics":"[00:02.00]cerca\n[00:04.00]fin"}])";
  auto r = lyrics::lrclib(body, 200);
  assert(r.synced && r.rank == 12 && r.lines.size() == 2 && r.lines[0].text == "cerca" && r.plain == "cerca");
  auto plain = lyrics::lrclib(R"([{"duration":200,"plainLyrics":"solo texto","syncedLyrics":null}])", 200);
  assert(!plain.synced && plain.plain == "solo texto" && plain.plainSource == "LRCLIB");
  assert(lyrics::lrclib("no es json", 200).plain.empty() && lyrics::lrclib("[]", 0).lines.empty());
  std::puts("lyrics: all checks passed");
}
