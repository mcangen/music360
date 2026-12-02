#pragma once
// Music360: letras sincronizadas en un hilo propio, como SponsorBlock, para que la red nunca frene el dibujo.
// Orden (el de Better Lyrics, con las fuentes abiertas sin clave ni verificación anti-bots):
//   1 Better Lyrics por sílaba   2 Unison por sílaba   5 Unison por palabra   7 Better Lyrics por línea
//   8 Unison por línea           12 LRCLIB por línea    (14 YouTube Music sin tiempos: en main.cpp)
//   15 Unison sin tiempos        16 LRCLIB sin tiempos
// Better Lyrics: API pública api.betterlyrics.org (sin clave solo responde lo que ya tiene en caché).
// Unison: catálogo de la comunidad de Better Lyrics, por id de vídeo. LRCLIB: lrclib.net.
#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "picojson.h"
#include "net.hpp"
#include "yt/client.hpp"
#include "yt/thread.hpp"

namespace lyrics {
struct Syl { double at = 0, end = 0; std::string text; };  // sílaba o palabra; el texto lleva su espacio final
struct Line { double at = 0, end = -1; std::string text; std::vector<Syl> syl; bool right = false; };
struct Result {
  std::string id, source, plain, plainSource;
  std::vector<Line> lines;
  bool synced = false;
  int rank = 99;  // puesto en la lista de prioridad; 99 = nada sincronizado
};

// "[mm:ss.xx]texto"; una línea puede llevar varias marcas. LRC mejorado: "<mm:ss.xx>palabra" marca cada palabra.
inline double clock(const std::string& s) {
  // "h:mm:ss.fff", "m:ss.fff", "ss.fff" o "12.3s"
  double total = 0, part = 0; size_t start = 0; char* end = nullptr; bool any = false;
  std::string t = s; if (!t.empty() && t.back() == 's') t.pop_back();
  for (size_t i = 0; i <= t.size(); ++i) if (i == t.size() || t[i] == ':') {
    std::string piece = t.substr(start, i - start);
    part = std::strtod(piece.c_str(), &end);
    if (piece.empty() || end != piece.c_str() + piece.size() || part < 0) return -1;
    total = total * 60 + part; start = i + 1; any = true;
  }
  return any ? total : -1;
}
inline std::vector<Line> parseLrc(const std::string& lrc) {
  std::vector<Line> out;
  for (const auto& raw : net::split(lrc, '\n')) {
    std::string line = raw; if (!line.empty() && line.back() == '\r') line.pop_back();
    std::vector<double> times; size_t p = 0;
    while (p < line.size() && line[p] == '[') {
      size_t close = line.find(']', p); if (close == std::string::npos) break;
      std::string tag = line.substr(p + 1, close - p - 1);
      size_t colon = tag.find(':'); double t = colon == std::string::npos ? -1 : clock(tag);
      if (t < 0 || !std::isdigit((unsigned char)tag[0])) break;
      times.push_back(t); p = close + 1;
    }
    std::string text = line.substr(p);
    std::vector<Syl> syl;
    for (size_t a; (a = text.find('<')) != std::string::npos;) {
      size_t b = text.find('>', a); if (b == std::string::npos) break;
      double t = clock(text.substr(a + 1, b - a - 1));
      if (t < 0) break;
      size_t next = text.find('<', b);
      std::string word = text.substr(b + 1, next == std::string::npos ? std::string::npos : next - b - 1);
      if (!syl.empty()) syl.back().end = t;
      if (!word.empty()) syl.push_back({t, t, word});
      text.erase(a, b - a + 1);
    }
    std::string plain; for (const auto& s : syl) plain += s.text;
    if (!syl.empty()) text = plain;
    while (!text.empty() && text.front() == ' ') text.erase(text.begin());
    while (!text.empty() && text.back() == ' ') text.pop_back();
    for (double t : times) out.push_back({t, -1, text, syl, false});
  }
  std::stable_sort(out.begin(), out.end(), [](const Line& a, const Line& b) { return a.at < b.at; });
  return out;
}

inline std::string xmlText(std::string s) {
  const std::pair<const char*, const char*> entities[] = {{"&amp;", "&"}, {"&lt;", "<"}, {"&gt;", ">"}, {"&quot;", "\""}, {"&apos;", "'"}, {"&#39;", "'"}};
  for (const auto& e : entities) for (size_t a; (a = s.find(e.first)) != std::string::npos;) s.replace(a, std::strlen(e.first), e.second);
  return s;
}
inline std::string attribute(const std::string& tag, const char* name) {
  std::string key = std::string(" ") + name + "=\"";
  size_t a = tag.find(key); if (a == std::string::npos) return {};
  a += key.size(); size_t b = tag.find('"', a);
  return b == std::string::npos ? std::string() : tag.substr(a, b - a);
}
// TTML de Better Lyrics y Unison: <p begin end ttm:agent> con <span begin end> por sílaba. Los coros de fondo
// (ttm:role="x-bg") se omiten; el segundo cantante (agent v2) va alineado a la derecha, como en la app.
inline std::vector<Line> parseTtml(const std::string& xml, bool& word) {
  std::vector<Line> out; word = false;
  for (size_t p = xml.find("<p "); p != std::string::npos; p = xml.find("<p ", p + 1)) {
    size_t headEnd = xml.find('>', p), close = xml.find("</p>", p);
    if (headEnd == std::string::npos || close == std::string::npos) break;
    std::string head = xml.substr(p, headEnd - p);
    Line line; line.at = clock(attribute(head, "begin")); line.end = clock(attribute(head, "end"));
    line.right = attribute(head, "ttm:agent") == "v2";
    if (line.at < 0) continue;
    std::string loose; int skip = 0;  // profundidad dentro de un coro de fondo
    for (size_t i = headEnd + 1; i < close;) {
      if (xml[i] != '<') {
        size_t lt = xml.find('<', i); std::string text = xmlText(xml.substr(i, std::min(lt, close) - i)); i = std::min(lt, close);
        if (skip) continue;
        if (!line.syl.empty()) line.syl.back().text += text; else loose += text;
        continue;
      }
      size_t gt = xml.find('>', i); if (gt == std::string::npos || gt > close) break;
      std::string tag = xml.substr(i, gt - i + 1); i = gt + 1;
      if (tag.rfind("</span", 0) == 0) { if (skip) --skip; continue; }
      if (tag.rfind("<span", 0) != 0) continue;
      if (skip || attribute(tag, "ttm:role") == "x-bg") { if (tag[tag.size() - 2] != '/') ++skip; continue; }
      double at = clock(attribute(tag, "begin")), end = clock(attribute(tag, "end"));
      if (at < 0) continue;  // <span> sin tiempos: su texto se suma a la sílaba anterior
      size_t lt = xml.find('<', i);
      line.syl.push_back({at, end < at ? at : end, xmlText(xml.substr(i, lt - i))}); i = lt;
    }
    if (line.syl.empty()) line.text = loose;
    else { word = true; for (const auto& s : line.syl) line.text += s.text; }
    while (!line.text.empty() && line.text.back() == ' ') line.text.pop_back();
    while (!line.text.empty() && line.text.front() == ' ') line.text.erase(line.text.begin());
    if (!line.syl.empty()) while (!line.syl.back().text.empty() && line.syl.back().text.back() == ' ') line.syl.back().text.pop_back();
    out.push_back(std::move(line));
  }
  std::stable_sort(out.begin(), out.end(), [](const Line& a, const Line& b) { return a.at < b.at; });
  return out;
}

// Índice de la línea que suena en pos (segundos); -1 antes de la primera.
inline int current(const std::vector<Line>& lines, double pos) {
  auto it = std::upper_bound(lines.begin(), lines.end(), pos, [](double t, const Line& l) { return t < l.at; });
  return int(it - lines.begin()) - 1;
}

// Los títulos de YouTube traen "(con X)", "(Official Video)", "[Lyrics]"...; las búsquedas usan el nombre limpio.
inline std::string lower(std::string s) { for (auto& c : s) c = (char)std::tolower((unsigned char)c); return s; }
// "Artista - Título" (vídeos musicales): si a la izquierda está el artista, el título es lo de la derecha.
inline std::string cleanTitle(std::string s, const std::string& artist = {}) {
  for (char open : {'(', '['}) {
    char close = open == '(' ? ')' : ']';
    for (size_t a; (a = s.find(open)) != std::string::npos;) {
      size_t b = s.find(close, a); if (b == std::string::npos) { s.erase(a); break; }
      s.erase(a, b - a + 1);
    }
  }
  for (const char* sep : {" - ", " | "}) {
    size_t a = s.find(sep); if (a == std::string::npos) continue;
    std::string left = s.substr(0, a), who = lower(artist);
    s = !who.empty() && lower(left).find(who.substr(0, who.find(' '))) != std::string::npos ? s.substr(a + 3) : left;
  }
  for (const char* feat : {" ft.", " ft ", " feat.", " feat ", " Ft.", " Feat."}) { size_t a = s.find(feat); if (a != std::string::npos) s.erase(a); }
  while (!s.empty() && s.back() == ' ') s.pop_back();
  while (!s.empty() && s.front() == ' ') s.erase(s.begin());
  return s;
}
// "KAROL G y Shakira" -> "KAROL G": el primer artista basta para encontrar la canción.
inline std::string mainArtist(std::string s) {
  for (const char* sep : {" y ", " & ", ", ", " x ", " feat", " e ", " and "}) { size_t a = s.find(sep); if (a != std::string::npos && a > 0) s.erase(a); }
  return s;
}

inline const picojson::object* object(const picojson::value& v) { return v.is<picojson::object>() ? &v.get<picojson::object>() : nullptr; }
inline std::string text(const picojson::object& o, const char* k) {
  auto it = o.find(k); return it != o.end() && it->second.is<std::string>() ? it->second.get<std::string>() : std::string();
}

// LRCLIB: prefiere la versión sincronizada cuya duración más se parece a la de la canción (±4 s).
inline Result lrclib(const std::string& body, double duration) {
  Result r; picojson::value v;
  if (!picojson::parse(v, body).empty() || !v.is<picojson::array>()) return r;
  const picojson::object* best = nullptr; double bestGap = 1e9; bool bestSynced = false;
  for (const auto& item : v.get<picojson::array>()) {
    const auto* o = object(item); if (!o) continue;
    auto it = o->find("duration");
    double d = it != o->end() && it->second.is<double>() ? it->second.get<double>() : 0;
    double gap = duration > 0 && d > 0 ? std::fabs(d - duration) : 0;
    if (duration > 0 && d > 0 && gap > 4) continue;
    bool synced = !text(*o, "syncedLyrics").empty();
    if (text(*o, "plainLyrics").empty() && !synced) continue;
    if (!best || (synced && !bestSynced) || (synced == bestSynced && gap < bestGap)) { best = o; bestGap = gap; bestSynced = synced; }
  }
  if (!best) return r;
  if (bestSynced) { r.lines = parseLrc(text(*best, "syncedLyrics")); r.synced = !r.lines.empty(); }
  r.plain = text(*best, "plainLyrics");
  if (r.synced) { r.rank = 12; r.source = "LRCLIB"; }
  if (!r.plain.empty()) r.plainSource = "LRCLIB";
  return r;
}
inline Result betterLyrics(const std::string& body) {
  Result r; picojson::value v; bool word = false;
  if (!picojson::parse(v, body).empty() || !object(v)) return r;
  std::string ttml = text(*object(v), "ttml");
  if (ttml.empty()) return r;
  r.lines = parseTtml(ttml, word); r.synced = !r.lines.empty();
  if (r.synced) { r.rank = word ? 1 : 7; r.source = "Better Lyrics"; }
  return r;
}
inline Result unison(const std::string& body) {
  Result r; picojson::value v; bool word = false;
  if (!picojson::parse(v, body).empty() || !object(v)) return r;
  auto it = object(v)->find("data"); if (it == object(v)->end() || !object(it->second)) return r;
  const auto& d = *object(it->second);
  std::string format = text(d, "format"), sync = text(d, "syncType"), lyrics = text(d, "lyrics");
  if (format == "ttml") { r.lines = parseTtml(lyrics, word); r.rank = word ? 2 : 8; }
  else if (format == "lrc") { r.lines = parseLrc(lyrics); word = std::any_of(r.lines.begin(), r.lines.end(), [](const Line& l) { return !l.syl.empty(); }); r.rank = word ? 5 : 8; }
  else if (format == "plain" && !lyrics.empty()) { r.plain = lyrics; r.plainSource = "Unison"; return r; }
  r.synced = !r.lines.empty();
  if (r.synced) r.source = "Unison"; else r.rank = 99;
  return r;
}

struct Worker {
  SDL_Mutex* mu = SDL_CreateMutex(); SDL_Condition* cv = SDL_CreateCondition();
  SDL_Thread* thread = nullptr;
  std::atomic_bool stop{false}, interrupted{false};
  std::string id, title, artist; double duration = 0; int mode = 0;
  bool pending = false, ready = false;
  Result reply;
  void init() { thread = yt::worker([](void* p) { static_cast<Worker*>(p)->run(); return 0; }, "Letras", this); }
  // mode: 0 todas las fuentes en orden, 2 solo LRCLIB (ajuste «Letras»)
  void select(const std::string& video, const std::string& name, const std::string& by, double seconds, int which = 0) {
    SDL_LockMutex(mu);
    id = video; title = cleanTitle(name, mainArtist(by)); artist = mainArtist(by); duration = seconds; mode = which; pending = true; ready = false; interrupted = true;
    SDL_SignalCondition(cv); SDL_UnlockMutex(mu);
  }
  bool poll(Result& out) {
    SDL_LockMutex(mu); bool got = ready; if (ready) { out = std::move(reply); ready = false; } SDL_UnlockMutex(mu);
    return got;
  }
  void run() {
    auto net = yt::https(&interrupted);
    auto get = [&](const std::string& url) {
      yt::Request q; q.url = url; q.agent = "Music360 (https://github.com/mcangen/music360)";
      q.maxBytes = 2 * 1024 * 1024; q.connectTimeoutMs = 6000; q.timeoutMs = 12000;
      auto res = net->send(q);
      // 404: no la tiene; 401: Better Lyrics sin caché pide clave; 429: límite por IP.
      LOG("letras: %s http=%ld erro=%s bytes=%u", url.substr(8, url.find('/', 8) - 8).c_str(), res.status, res.error.c_str(), (unsigned)res.body.size());
      return res.status == 200 && res.error.empty() ? res.body : std::string();
    };
    while (!stop) {
      SDL_LockMutex(mu);
      while (!stop && !pending) SDL_WaitConditionTimeout(cv, mu, 100);
      if (stop) { SDL_UnlockMutex(mu); break; }
      auto video = id, name = title, by = artist; double seconds = duration; int which = mode; pending = false; interrupted = false;
      SDL_UnlockMutex(mu);
      Result best;
      auto consider = [&](Result r) {
        if (best.plain.empty() && !r.plain.empty()) { best.plain = r.plain; best.plainSource = r.plainSource; }
        if (r.synced && r.rank < best.rank) { auto plain = best.plain, from = best.plainSource; best = std::move(r); best.plain = plain; best.plainSource = from; }
      };
      std::string q = "s=" + net::urlEncode(name) + "&a=" + net::urlEncode(by) + (seconds > 0 ? "&d=" + std::to_string(int(std::lround(seconds))) : "");
#ifndef __XSDK__
      // Solo PC, para probar el dibujo sin red: XT_LYRICS_FILE con una respuesta de Better Lyrics guardada.
      if (const char* file = std::getenv("XT_LYRICS_FILE")) {
        std::string body; if (FILE* f = std::fopen(file, "rb")) { char b[8192]; size_t n; while ((n = std::fread(b, 1, sizeof b, f))) body.append(b, n); std::fclose(f); }
        consider(betterLyrics(body)); which = -1;
      }
#endif
      if (which == 0) consider(betterLyrics(get("https://api.betterlyrics.org/getLyrics?" + q)));
      if (which == 0 && best.rank > 2 && !stop && !interrupted) consider(unison(get("https://unison.betterlyrics.org/lyrics?v=" + net::urlEncode(video))));
      // Sin plano de Unison (puesto 15), LRCLIB aporta el suyo (16) aunque ya haya letra sincronizada.
      if (which >= 0 && (best.rank > 8 || best.plain.empty()) && !stop && !interrupted)
        consider(lrclib(get("https://lrclib.net/api/search?track_name=" + net::urlEncode(name) + "&artist_name=" + net::urlEncode(by)), seconds));
      best.id = video;
      LOG("letras: %s fonte=%s puesto=%d linhas=%u texto=%s", video.c_str(), best.source.c_str(), best.rank, (unsigned)best.lines.size(), best.plainSource.c_str());
      SDL_LockMutex(mu);
      if (video == id && !pending) { reply = std::move(best); ready = true; }  // otra canción elegida mientras tanto: se descarta
      SDL_UnlockMutex(mu);
    }
  }
  void close() {
    if (!mu) return;
    SDL_LockMutex(mu); stop = true; interrupted = true; SDL_BroadcastCondition(cv); SDL_UnlockMutex(mu);
    if (thread) SDL_WaitThread(thread, nullptr);
    SDL_DestroyCondition(cv); SDL_DestroyMutex(mu); thread = nullptr; mu = nullptr; cv = nullptr;
  }
  ~Worker() { close(); }
};
}  // namespace lyrics
