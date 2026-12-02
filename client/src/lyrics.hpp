#pragma once
// Music360: letras de LRCLIB (lrclib.net), sincronizadas cuando las hay. Un hilo propio, como SponsorBlock,
// para que la red nunca frene el dibujo. YouTube Music solo da letra sin tiempos a este cliente (ver main.cpp).
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>
#include "picojson.h"
#include "net.hpp"
#include "yt/client.hpp"
#include "yt/thread.hpp"

namespace lyrics {
struct Line { double at = 0; std::string text; };
struct Result { std::string id; std::vector<Line> lines; std::string plain; bool synced = false; };

// "[mm:ss.xx]texto"; una línea puede llevar varias marcas. Las líneas sin marca ([ar:..], vacías) se descartan.
inline std::vector<Line> parseLrc(const std::string& lrc) {
  std::vector<Line> out;
  for (const auto& raw : net::split(lrc, '\n')) {
    std::string line = raw; if (!line.empty() && line.back() == '\r') line.pop_back();
    std::vector<double> times; size_t p = 0;
    while (p < line.size() && line[p] == '[') {
      size_t close = line.find(']', p); if (close == std::string::npos) break;
      std::string tag = line.substr(p + 1, close - p - 1); size_t colon = tag.find(':');
      char* end = nullptr; long mm = colon == std::string::npos ? -1 : std::strtol(tag.c_str(), &end, 10);
      if (colon == std::string::npos || end != tag.c_str() + colon || mm < 0) break;
      double ss = std::strtod(tag.c_str() + colon + 1, &end);
      if (end != tag.c_str() + tag.size() || ss < 0 || ss >= 60) break;
      times.push_back(mm * 60.0 + ss); p = close + 1;
    }
    std::string text = line.substr(p);
    while (!text.empty() && text.front() == ' ') text.erase(text.begin());
    for (double t : times) out.push_back({t, text});
  }
  std::stable_sort(out.begin(), out.end(), [](const Line& a, const Line& b) { return a.at < b.at; });
  return out;
}

// Índice de la línea que suena en pos (segundos); -1 antes de la primera.
inline int current(const std::vector<Line>& lines, double pos) {
  auto it = std::upper_bound(lines.begin(), lines.end(), pos, [](double t, const Line& l) { return t < l.at; });
  return int(it - lines.begin()) - 1;
}

// Los títulos de YouTube traen "(con X)", "(Official Video)", "[Lyrics]"...; LRCLIB busca por el nombre limpio.
inline std::string cleanTitle(std::string s) {
  for (char open : {'(', '['}) {
    char close = open == '(' ? ')' : ']';
    for (size_t a; (a = s.find(open)) != std::string::npos;) {
      size_t b = s.find(close, a); if (b == std::string::npos) { s.erase(a); break; }
      s.erase(a, b - a + 1);
    }
  }
  for (const char* sep : {" - ", " | "}) { size_t a = s.find(sep); if (a != std::string::npos) s.erase(a); }
  while (!s.empty() && s.back() == ' ') s.pop_back();
  while (!s.empty() && s.front() == ' ') s.erase(s.begin());
  return s;
}
// "KAROL G y Shakira" -> "KAROL G": el primer artista basta para encontrar la canción.
inline std::string mainArtist(std::string s) {
  for (const char* sep : {" y ", " & ", ", ", " x ", " feat", " e ", " and "}) { size_t a = s.find(sep); if (a != std::string::npos && a > 0) s.erase(a); }
  return s;
}
inline std::string searchUrl(const std::string& title, const std::string& artist) {
  return "https://lrclib.net/api/search?track_name=" + net::urlEncode(cleanTitle(title)) + "&artist_name=" + net::urlEncode(mainArtist(artist));
}

// Prefiere la versión sincronizada cuya duración más se parece a la de la canción (±4 s); si no, la letra simple.
inline Result choose(const std::string& body, double duration) {
  Result r; picojson::value v;
  if (!picojson::parse(v, body).empty() || !v.is<picojson::array>()) return r;
  const picojson::object* best = nullptr; double bestGap = 1e9; bool bestSynced = false;
  for (const auto& item : v.get<picojson::array>()) {
    if (!item.is<picojson::object>()) continue;
    const auto& o = item.get<picojson::object>();
    auto str = [&](const char* k) { auto it = o.find(k); return it != o.end() && it->second.is<std::string>() ? it->second.get<std::string>() : std::string(); };
    auto it = o.find("duration");
    double d = it != o.end() && it->second.is<double>() ? it->second.get<double>() : 0;
    double gap = duration > 0 && d > 0 ? std::fabs(d - duration) : 0;
    if (duration > 0 && d > 0 && gap > 4) continue;
    bool synced = !str("syncedLyrics").empty();
    if (str("plainLyrics").empty() && !synced) continue;
    if (!best || (synced && !bestSynced) || (synced == bestSynced && gap < bestGap)) { best = &o; bestGap = gap; bestSynced = synced; }
  }
  if (!best) return r;
  auto get = [&](const char* k) { auto it = best->find(k); return it != best->end() && it->second.is<std::string>() ? it->second.get<std::string>() : std::string(); };
  if (bestSynced) { r.lines = parseLrc(get("syncedLyrics")); r.synced = !r.lines.empty(); }
  r.plain = get("plainLyrics");
  return r;
}

struct Worker {
  SDL_Mutex* mu = SDL_CreateMutex(); SDL_Condition* cv = SDL_CreateCondition();
  SDL_Thread* thread = nullptr;
  std::atomic_bool stop{false}, interrupted{false};
  std::string id, url; double duration = 0;
  bool pending = false, ready = false;
  Result reply;
  void init() { thread = yt::worker([](void* p) { static_cast<Worker*>(p)->run(); return 0; }, "Letras", this); }
  void select(const std::string& video, const std::string& title, const std::string& artist, double seconds) {
    SDL_LockMutex(mu);
    id = video; url = searchUrl(title, artist); duration = seconds; pending = true; ready = false; interrupted = true;
    SDL_SignalCondition(cv); SDL_UnlockMutex(mu);
  }
  bool poll(Result& out) {
    SDL_LockMutex(mu); bool got = ready; if (ready) { out = std::move(reply); ready = false; } SDL_UnlockMutex(mu);
    return got;
  }
  void run() {
    auto net = yt::https(&interrupted);
    while (!stop) {
      SDL_LockMutex(mu);
      while (!stop && !pending) SDL_WaitConditionTimeout(cv, mu, 100);
      if (stop) { SDL_UnlockMutex(mu); break; }
      auto video = id; auto address = url; double seconds = duration; pending = false; interrupted = false;
      SDL_UnlockMutex(mu);
      yt::Request q; q.url = address; q.agent = "Music360 (https://github.com/mcangen/music360)";
      q.maxBytes = 1024 * 1024; q.connectTimeoutMs = 6000; q.timeoutMs = 12000;
      auto res = net->send(q);
      Result r = res.status == 200 && res.error.empty() ? choose(res.body, seconds) : Result{};
      r.id = video;
      LOG("letras: %s http=%ld erro=%s sincronizada=%d linhas=%u", video.c_str(), res.status, res.error.c_str(), (int)r.synced, (unsigned)r.lines.size());
      SDL_LockMutex(mu);
      if (video == id && !pending) { reply = std::move(r); ready = true; }  // otra canción elegida mientras tanto: se descarta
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
