// Music360: analizador LRC y elección de resultados de LRCLIB, sin red.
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

  assert(lyrics::cleanTitle("Hips Don't Lie (con Wyclef Jean) [Official Video]") == "Hips Don't Lie");
  assert(lyrics::cleanTitle("Shakira - Waka Waka") == "Shakira");
  assert(lyrics::mainArtist("KAROL G y Shakira") == "KAROL G");
  assert(lyrics::mainArtist("Shakira") == "Shakira");

  const char* body = R"([
    {"duration":240,"plainLyrics":"lejos","syncedLyrics":"[00:01.00]lejos"},
    {"duration":201,"plainLyrics":"solo texto","syncedLyrics":null},
    {"duration":199,"plainLyrics":"cerca","syncedLyrics":"[00:02.00]cerca\n[00:04.00]fin"}])";
  auto r = lyrics::choose(body, 200);
  assert(r.synced && r.lines.size() == 2 && r.lines[0].text == "cerca" && r.plain == "cerca");
  auto plain = lyrics::choose(R"([{"duration":200,"plainLyrics":"solo texto","syncedLyrics":null}])", 200);
  assert(!plain.synced && plain.plain == "solo texto");
  assert(lyrics::choose("no es json", 200).plain.empty() && lyrics::choose("[]", 0).lines.empty());
  std::puts("lyrics: 14 checks passed");
}
