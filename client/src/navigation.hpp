#pragma once
#include "music_shortcut_art.hpp"
#include "lyrics.hpp"

struct NavItem {
  std::string type, id, title, channel, image, channelId, section;
  int duration = 0;
  yt::Membership members = yt::Membership::None;
  std::vector<std::string> titleLines; std::string byline;
  bool shortForm = false;
  Video video() const { Video v; v.id = id; v.title = title; v.channel = channel; v.dur = duration; v.members = members; return v; }
};
struct NavPage : ItemGrid {
  yt::search::Filters filters;
  std::string filterLabel;
  std::vector<std::string> filterLines;
  std::string kind, id, query, tab = "videos", title, subtitle, image, channelId, error, displayTitle, displaySub, banner, historyVideo, laterVideo;
  std::vector<NavItem> items, channels;
  bool music = false, direct = false, native = false, loading = true, more = false, subscribed = false;
  std::string musicSource, musicLabel;
  int sel = 0, channelSel = 0, zone = 3, tabSel = 0, offset = 0;
  struct Shelf { int first, end, selected; std::string title; };
  std::vector<Shelf> shelves;
  int shelf = 0;
  bool musicHome() const { return kind == "music"; }
  // Music360: tarjetas cuadradas más pequeñas en música, como M360 (6 columnas; 4 en 4:3 o con texto grande).
  int columns() const { return music ? (ui::narrow || ui::large ? 4 : 6) : ui::columns(4); }
  void grid(int cols, bool hide) { ItemGrid::build(items,sel,cols,hide && !(kind == "channel" && tab == "shorts")); }
  int gridRow() const { return ItemGrid::gridRow(sel); }
  int gridPosition() const { return ItemGrid::gridPosition(sel); }
  bool moveGrid(int horizontal, int vertical) { return ItemGrid::moveGrid(sel,horizontal,vertical); }
  float scroll = 0;
  uint64_t stamp = 0;
  std::string path() const {
    return "/api/nav?kind=" + kind + "&id=" + net::urlEncode(id) + "&q=" + net::urlEncode(query) + "&tab=" + tab + "&filter=" + std::to_string(tabSel) + (kind=="search" ? "&params="+net::urlEncode(filters.params()) : "");
  }
};
struct Navigation {
  local::Library* local = nullptr;
  bool signedIn = false;
  uint64_t localRevision = 0;
  i18n::Lang localLang = i18n::Lang::Count;
  std::vector<NavPage> pages;
  uint64_t serial = 0, actionStamp = 0;
  bool ownsQueue = false, cancelQueue = false, busy = false, musicSession = false, musicNow = false, lyricsOpen = true, unsubscribe = false;  // Music360: la letra se ve por defecto
  std::string actionPath, lyrics, lyricsId;
  std::vector<std::string> lyricLines; int lyricScroll = 0;
  std::vector<NavItem> queue;
  std::string nowId, nowImage, nowTitle, nowArtist, nowError, noLyrics, nowTitleShort, nowArtistShort, barTitle, barArtist;
  bool queueOpen = false;  // Music360: panel de la cola en el reproductor (como la letra)
  bool shuffle = false;
  int repeat = 0;  // 0 no, 1 toda la cola, 2 la canción
  std::vector<lyrics::Line> syncedLines;  // letra con tiempos; vacía si solo hay texto
  std::string lrclibPlain, lyricsSource, plainSource;  // lrclibPlain: el mejor texto sin tiempos (Unison o LRCLIB)
  bool lyricsLoading = false;
  // Cada verso ya colocado: sus sílabas (o palabras, con el tiempo repartido si la fuente solo da líneas) en renglones.
  struct Piece { int row; float x, w; double at, end; std::string text; };
  std::vector<std::vector<Piece>> syncedPieces;
  std::vector<int> syncedRowCount;
  std::vector<float> syncedTop;                      // posición de cada verso dentro de la letra
  float lyricOffset = 0;                             // desplazamiento animado hacia el verso que suena
  static float lyricGap() { return 26; }
  static int lyricFont() { return ui::F_BIG; }
  void setSynced(gfx::Gfx& g, std::vector<lyrics::Line> lines) {
    const int font = lyricFont();
    float w = ui::W - panelX() - 48, lh = g.fonts[font].lineH, y = 0;
    syncedPieces.clear(); syncedRowCount.clear(); syncedTop.clear();
    for (size_t i = 0; i < lines.size(); ++i) {
      const auto& l = lines[i];
      std::vector<lyrics::Syl> syl = l.syl;
      if (syl.empty() && !l.text.empty()) {
        double end = l.end > l.at ? l.end : i + 1 < lines.size() ? lines[i + 1].at : l.at + 4;
        end = std::min(end, l.at + 8);
        auto words = net::split(l.text, ' '); size_t chars = 0; for (const auto& wd : words) chars += wd.size() + 1;
        double t = l.at;
        for (size_t k = 0; k < words.size(); ++k) {
          if (words[k].empty()) continue;
          double d = (end - l.at) * double(words[k].size() + 1) / double(std::max<size_t>(1, chars));
          syl.push_back({t, t + d, words[k] + (k + 1 < words.size() ? " " : "")}); t += d;
        }
      }
      std::vector<Piece> pieces; float x = 0; int row = 0;
      for (size_t k = 0; k < syl.size();) {
        size_t e = k; float ww = 0;
        for (;; ++e) { ww += gfx::textWidth(g, font, syl[e].text); if ((!syl[e].text.empty() && syl[e].text.back() == ' ') || e + 1 == syl.size()) break; }
        if (x > 0 && x + ww > w + 12) { ++row; x = 0; }  // corta solo entre palabras; el espacio final puede sobrar
        for (size_t j = k; j <= e; ++j) { float tw = gfx::textWidth(g, font, syl[j].text); pieces.push_back({row, x, tw, syl[j].at, syl[j].end, syl[j].text}); x += tw; }
        k = e + 1;
      }
      if (l.right) {  // segundo cantante: cada renglón pegado a la derecha
        std::vector<float> width(size_t(row) + 1, 0);
        for (const auto& p : pieces) width[size_t(p.row)] = std::max(width[size_t(p.row)], p.x + p.w);
        for (auto& p : pieces) p.x += w - width[size_t(p.row)];
      }
      syncedTop.push_back(y); syncedRowCount.push_back(row + 1); syncedPieces.push_back(std::move(pieces));
      y += float(row + 1) * lh + lyricGap();
    }
    syncedLines = std::move(lines); lyricLines.clear(); lyricScroll = 0; lyricOffset = 0;
  }
  // Letra sin tiempos: cada línea del texto en renglones de la misma letra grande; las vacías separan estrofas.
  void setPlain(gfx::Gfx& g, const std::string& text) {
    float w = ui::W - panelX() - 48; lyricLines.clear(); lyricScroll = 0;
    for (auto para : net::split(text, '\n')) {
      if (!para.empty() && para.back() == '\r') para.pop_back();
      if (para.empty()) { lyricLines.push_back(""); continue; }
      for (const auto& row : gfx::wrap(g, lyricFont(), para, w, 3)) lyricLines.push_back(row);
    }
  }
  std::vector<std::string> nextTitles;
  K nowErrorKey = K::None;
  int nowSel = 3, nowZone = 0, menuSel = 0;  // Music360: el foco del reproductor empieza en reproducir/pausa
  bool menu = false;
  NavItem menuItem;
  NavPage& page() { return pages.back(); }
  void load(Worker& worker, i18n::Lang lang, bool fresh = false, bool append = false) {
    auto& p = page(); p.loading = true; p.error.clear(); p.stamp = ++serial;
    p.more = false;
    if (!append) { p.offset = 0; p.items.clear(); p.channels.clear(); p.channelSel = p.shelf = 0; p.shelves.clear(); p.gridSize = -1; }
    if (p.kind == "local_later" || p.kind == "local_history" || (p.kind == "library" && !signedIn)) { p.loading=false; localRevision=0; return; }
    // Music360: biblioteca, recientes y favoritos son de la cuenta; sin sesión, se explica en vez de pedirlos.
    if (!signedIn && (p.kind == "music_library" || p.kind == "music_recent" || (p.kind == "music_playlist" && p.id == "VLLM"))) {
      p.loading = false; p.error = i18n::get(lang, K::MusicSignIn); return;
    }
    std::string path = p.path() + "&lang=" + i18n::code(lang) + "&offset=" + std::to_string(p.offset) + "&fresh=" + (fresh ? "1" : "0");
    Job job{6, path, p.stamp};
    job.query = p.query; job.lang = lang; worker.add(job, true);
  }
  void open(Worker& worker, i18n::Lang lang, std::string kind, std::string id = "", std::string query = "", bool music = false, yt::search::Filters filters = {}) {
    // As telas guardam seleção e rolagem; B não refaz a consulta de onde o usuário veio.
    if (pages.size() >= 12) pages.erase(pages.begin() + 1);
    NavPage p; p.kind = kind; p.id = id; p.query = query; p.music = music; p.filters=filters;
    if (kind == "music") p.tabSel = query == "charts" ? 1 : query == "mixes" ? 2 : 0;
    pages.push_back(std::move(p)); load(worker, lang);
  }
  void channelFromVideo(Worker& worker, i18n::Lang lang, const std::string& id) {
    NavPage p; p.kind = "channel"; p.stamp = ++serial; pages.push_back(std::move(p));
    worker.add({6, "/api/nav/channel?id=" + id + "&lang=" + i18n::code(lang), page().stamp}, true);
  }
  static bool parse(const std::string& body, NavPage& p, bool append = false) {
    auto lines = net::split(body, '\n'); auto h = net::split(lines[0], '\t');
    if (h.empty() || h[0] != "ok" || h.size() < 7) { p.error = h.size() > 1 ? h[1] : ""; return false; }
    if (!append) { p.title = h[1]; p.subtitle = h[2]; p.image = h[3]; p.subscribed = h[4] == "1"; p.channelId = h[6];
      p.banner = h.size() > 7 ? h[7] : ""; p.historyVideo = h.size() > 8 ? h[8] : ""; p.laterVideo = h.size() > 9 ? h[9] : "";
      p.musicSource = h.size() > 10 ? h[10] : "";
    }
    if (p.kind == "channel" && p.id.empty()) p.id = p.channelId;
    p.more = h[5] == "1";
    for (size_t i = 1; i < lines.size(); i++) {
      auto f = net::split(lines[i], '\t'); if (f.size() < 8 || f[1].empty()) continue;
      NavItem item{f[0], f[1], f[2], f[3], f[5], f[6], f[7], std::atoi(f[4].c_str())};
      if (f.size() > 8) item.members = yt::membershipWire(f[8]);
      if (f.size() > 9) item.shortForm = f[9] == "short";
      p.offset++;
      if (p.kind == "subscriptions" && item.type == "channel") p.channels.push_back(item);
      else p.items.push_back(item);
    }
    return true;
  }
  void arrived(const Result& r, gfx::Gfx& g, i18n::Lang lang) {
    for (auto& p : pages) if (p.stamp == r.stamp) {
      p.loading = false;
      if (r.feed.error != K::None) { p.error = i18n::get(lang, K::NoResponse); return; }
      bool first = p.offset == 0;
      p.native = r.catalog || r.localAccount;
      size_t start = p.items.size();
      p.direct = r.feed.direct;
      if (p.direct) {
        p.title = p.query; p.subtitle = i18n::get(lang, K::Console); p.more = false;
        for (const auto& v : r.feed.items) {
          NavItem item{"video",v.id,v.title,v.channel,v.id,"","",v.dur,v.members};
          item.shortForm=v.shortForm; p.items.push_back(std::move(item));
        }
        p.offset = (int)p.items.size();
      } else if (!parse(r.feed.title, p, !first) && p.error.empty()) p.error = i18n::get(lang, K::BadResponse);
      if (p.error=="account_music_unavailable") p.error=i18n::get(lang,K::MusicAccountUnavailable);
      if (p.error=="signed_out") p.error=i18n::get(lang,p.music ? K::MusicSignIn : K::AccountRequired);
      if (p.musicHome()) p.musicLabel=p.musicSource.empty() ? "" : gfx::ellipsize(g,ui::F_TINY,
          i18n::get(lang,p.musicSource=="public" ? K::PublicMusic : K::YourMusic),ui::narrow ? ui::W-364 : 480);
      // Music360: la Biblioteca también abre con Escuchadas recientemente y Música que te gusta, antes de las listas.
      bool library = first && p.kind == "music_library" && p.error.empty();
      if (library || (first && p.musicHome() && p.query.empty() && p.error.empty() && (p.musicSource=="web" || p.musicSource=="tv"))) {
        std::vector<NavItem> shortcuts;
        for (auto entry : {std::pair<const char*,K>{"music_recent",K::MusicRecent},{"music_library",K::Playlists},{"music_playlist",K::MusicLiked}}) {
          if (library && std::string(entry.first) == "music_library") continue;
          NavItem item; item.type=entry.first; item.id=item.type=="music_playlist" ? "VLLM" : "ACCOUNT";
          item.image="local:"+item.type;
          item.title=i18n::get(lang,entry.second); item.section=i18n::get(lang,K::YourMusic);
          shortcuts.push_back(std::move(item));
        }
        p.items.insert(p.items.begin(),shortcuts.begin(),shortcuts.end());
      }
      if (p.kind=="library") localRevision=0;
      if (first && p.kind == "library" && p.error.empty()) {
        NavItem history; history.type = "history"; history.id = "HISTORY"; history.title = i18n::get(lang, K::History);
        NavItem later; later.type = "later"; later.id = "WL"; later.title = i18n::get(lang, K::WatchLater);
        NavItem mixes; mixes.type = "mixes"; mixes.id = "MIXES"; mixes.title = i18n::get(lang, K::Mixes);
        history.image = p.historyVideo; later.image = p.laterVideo;
        for (const auto& item : p.items) if (item.id.starts_with("RD") || item.id.starts_with("VLRD")) { mixes.image = item.image; break; }
        p.items.insert(p.items.begin(), {history, later, mixes});
      }
      format(p,g,lang,start);
      return;
    }
  }
  void format(NavPage& p, gfx::Gfx& g, i18n::Lang lang, size_t start=0) {
      for (size_t i = start; i < p.items.size(); i++) {
        auto& item = p.items[i];
        if (p.musicHome()) {
          if (p.shelves.empty() || (i && item.section != p.items[i-1].section)) {
            const std::string heading = item.section.empty() ? i18n::get(lang, K::Music) : item.section;
            p.shelves.push_back({(int)i, (int)i, (int)i, gfx::ellipsize(g, ui::F_H2, heading, ui::W-200)});
          }
          p.shelves.back().end = (int)i + 1;
          item.titleLines = {gfx::ellipsize(g, ui::F_CARD, item.title, homeArt())};
          item.byline = gfx::ellipsize(g, ui::F_SMALL, item.channel, homeArt());
          continue;
        }
        float width = std::floor((ui::W-200-(p.columns()-1)*24)/p.columns());
        if (item.shortForm) width = std::min(width*.5f,112.f);
        item.titleLines = gfx::wrap(g, item.shortForm ? ui::F_SMALL : ui::F_KEY, item.title, width-(p.kind=="library" && !item.shortForm ? 24 : 0), 2);
        std::string by = item.type == "album" ? std::string(i18n::get(lang, K::Album)) + (item.channel.empty() ? "" : " · " + item.channel) :
            item.type == "artist" ? i18n::get(lang, K::Artist) : item.channel;
        item.byline = gfx::ellipsize(g, item.shortForm ? ui::F_TINY : ui::F_CHAN, by, width);
      }
      for (auto& item : p.channels) item.byline = gfx::ellipsize(g, ui::F_CHAN, item.title, 142);
      int font = p.music && !p.musicHome() ? ui::F_HERO : ui::F_BIG;
      if (p.kind == "music_search" && !p.query.empty()) p.title = "“" + p.query + "”";  // Music360: lo buscado como título
      std::string title = p.kind == "music" || p.kind == "library" || p.kind == "subscriptions" || p.kind == "later" || p.kind == "history" || p.title.empty() ? i18n::get(lang, titleKey(p)) : p.title;
      p.displayTitle = gfx::ellipsize(g, font, title, ui::W-200-(p.kind=="channel" || p.kind=="playlist" || p.kind=="album" || p.kind=="music_playlist" ? 280 : 0)-(p.image.empty() ? 0 : p.music ? 110 : 96));
      std::string sub = p.subtitle;
      if (p.kind == "playlist" || p.kind == "music_playlist" || p.kind == "album" || p.kind == "later" || p.kind == "radio")
        sub = std::string(i18n::get(lang, K::QueueLimit)) + (sub.empty() ? "" : " · " + sub);
      p.displaySub = gfx::ellipsize(g, ui::F_CHAN, sub, 680);
      LOG("navegação %s: %u itens, %u canais, foco %d, zona %d", p.kind.c_str(), (unsigned)p.items.size(), (unsigned)p.channels.size(), p.sel, p.zone);
  }
  void refreshLocal(gfx::Gfx& g, i18n::Lang lang) {
    if (!local || pages.empty()) return;
    auto& p=page();
    bool list=p.kind=="local_later" || p.kind=="local_history", library=p.kind=="library";
    if ((!list && !library) || (localRevision==local->revision && localLang==lang)) return;
    localRevision=local->revision; localLang=lang;
    if (list) {
      p.items.clear(); p.loading=p.more=false; p.direct=true; p.image.clear();
      p.subtitle=i18n::get(lang,K::LocalOnly);
      for (const auto& e:p.kind=="local_later"?local->later:local->history) p.items.push_back({"video",e.id,e.title,e.channel,e.id,"","",e.duration});
    } else {
      p.items.erase(std::remove_if(p.items.begin(),p.items.end(),[](const NavItem& i){return i.type=="local_later" || i.type=="local_history";}),p.items.end());
      NavItem later,history; later.type="local_later";later.id="LOCAL_LATER";later.title=i18n::get(lang,K::LocalLater);
      history.type="local_history";history.id="LOCAL_HISTORY";history.title=i18n::get(lang,K::LocalHistory);
      if(!local->later.empty())later.image=local->later.front().id;
      if(!local->history.empty())history.image=local->history.front().id;
      p.items.insert(p.items.begin(),{later,history});
      if(!signedIn){p.loading=p.more=false;p.direct=true;p.error.clear();p.subtitle=i18n::get(lang,K::LocalOnly);}
    }
    if(!p.items.empty())p.sel=std::clamp(p.sel,0,int(p.items.size())-1);else p.sel=0;
    format(p,g,lang);
  }
  void action(Worker& worker, const std::string& path) {
    if (busy) return;
    busy = true; actionPath = path; actionStamp = ++serial; worker.add({6, path, actionStamp}, true);
  }
  static void artwork(gfx::Gfx& g, Thumbs& thumbs, Worker& worker, const std::string& id, uint64_t frame, float x, float y, float w, float h, bool square = false, bool round = false, bool direct = false, bool portrait = false, float bottom = 1e9f) {
    float visibleH=std::min(h,bottom-y);
    if (visibleH <= 0) return;
    if (visibleH == h && musicShortcutArt(g,id,x,y,w,h)) return;
    float radius = round ? w / 2 : square ? 6 : 12;
    const auto* s = id.empty() ? nullptr : thumbs.get(worker, id, frame, direct);
    if (s) {
      float crop = portrait ? (float)thumbs.height / thumbs.width * 9/16 : square ? (float)thumbs.height / thumbs.width : 1;
      if (visibleH < h) gfx::imagePart(g,s->tex,x,y,w,visibleH,.5f-crop/2,0,.5f+crop/2,visibleH/h,{1,1,1,1});
      else gfx::image(g, s->tex, x, y, w, h, radius, {1,1,1,1}, crop);
    } else gfx::rect(g, x, y, w, visibleH, ui::SURFACE2, radius);
  }
  static float homeArt() { return ui::large ? 128 : 148; }
  // Music360: fondo de M360, un velo violeta que se funde con el negro.
  static void musicBackdrop(gfx::Gfx& g) { gfx::vgrad(g, 96, 0, ui::W-96, 300, rgb(0x241d2b), ui::BG); }
  static void circle(gfx::Gfx& g, float cx, float cy, float r, Color c) { gfx::rect(g, cx - r, cy - r, r * 2, r * 2, c, r); }
  static K titleKey(const NavPage& p) {
    if (p.kind == "local_later") return K::LocalLater;
    if (p.kind == "local_history") return K::LocalHistory;
    if (p.kind == "library") return K::Library;
    if (p.kind == "subscriptions") return K::Subscriptions;
    if (p.kind == "history") return K::History;
    if (p.kind == "later") return K::WatchLater;
    if (p.kind == "music") return K::Music;
    if (p.kind == "music_recent") return K::MusicRecent;
    if (p.kind == "music_library") return K::Library;
    if (p.kind == "radio") return K::Radio;
    if (p.kind == "search" || p.kind == "music_search") return K::Results;
    if (p.kind == "playlist" || p.kind == "music_playlist") return K::Playlists;
    if (p.kind == "album") return K::Album;
    if (p.kind == "artist") return K::Artist;
    return K::Channel;
  }
  void draw(gfx::Gfx& g, Thumbs& thumbs, Worker& worker, uint64_t frame, uint64_t now, i18n::Lang lang, bool contentFocus, bool hideShorts = false) {
    if (pages.empty()) return;
    refreshLocal(g,lang);
    auto tr = [&](K k) { return i18n::get(lang, k); };
    auto& p = page();
    bool home = p.musicHome();
    bool hasBanner = !p.banner.empty();
    if (hasBanner) {
      if (const auto* cover = thumbs.get(worker, p.banner, frame, p.direct, true)) {
        gfx::image(g, cover->tex, 96, 0, Thumbs::bannerWidth, Thumbs::bannerHeight);
        gfx::hgrad(g, 96, 0, 780, Thumbs::bannerHeight, {0,0,0,0.55f}, {0,0,0,0});
        gfx::vgrad(g, 96, 0, Thumbs::bannerWidth, Thumbs::bannerHeight, {0,0,0,0.10f}, ui::BG);
      }
    }
    if (p.music) musicBackdrop(g);
    float tx = 136;
    if (!home && !p.image.empty()) { artwork(g, thumbs, worker, p.image, frame, tx, p.music ? 46 : 28, p.music ? 86 : 72, p.music ? 86 : 72, true, p.kind == "channel" || p.kind == "artist"); tx += p.music ? 110 : 96; }

    int titleFont = p.music && !p.musicHome() ? ui::F_HERO : ui::F_BIG;
    if (home) {
      // Music360: la caja de búsqueda de M360 ocupa el lugar del título; Y la abre.
      float pw = std::min(520.f, ui::W-136-64);
      Color pill = ui::mix(ui::BG, rgb(0xffffff), 0.09f);
      gfx::rect(g, 136, 24, pw, 48, pill, 24);
      icon(g, 1, 166, 48, ui::MUTED, pill);
      gfx::textBox(g, ui::F_BODY, gfx::ellipsize(g, ui::F_BODY, tr(K::MusicSearch), pw-150), 194, 36, pw-150, ui::MUTED);
      hint(g, 136+pw-52, 36, "Y", XY, "");
      if (!p.musicLabel.empty() && !ui::narrow) gfx::textBox(g, ui::F_TINY, p.musicLabel, 136+pw+20, 42, ui::W-136-pw-84, ui::MUTED);
    } else gfx::textBox(g, titleFont, p.displayTitle.empty() ? tr(titleKey(p)) : p.displayTitle, tx, p.music ? 42 : 28, ui::W-tx-64, ui::TEXT);
    if (!home) gfx::text(g, ui::F_CHAN, p.displaySub, tx, p.music ? 103 : 82, ui::MUTED);
    bool channel = p.kind == "channel", playlist = p.kind == "playlist" || p.kind == "album" || p.kind == "music_playlist" || p.kind == "music_recent" || p.kind == "later" || p.kind == "radio";
    if (channel || playlist) {
      bool f = contentFocus && p.zone == 0;
      gfx::rect(g, ui::W-316, p.music ? 64 : 32, 252, 54, f ? ui::TEXT : ui::SURFACE2, 27);
      gfx::text(g, ui::F_KEY, tr(channel ? p.subscribed ? K::Subscribed : K::Subscribe : K::PlayAll), ui::W-190, p.music ? 80 : 48, f ? ui::INK : ui::TEXT, 1);
    }
    if (p.kind=="search") {
      float hx=hint(g,136,126,"LB",XG,tr(K::SearchFilters));
      for (size_t row=0;row<p.filterLines.size();++row) gfx::textBox(g,ui::F_CHAN,p.filterLines[row],hx,122+row*30,ui::W-hx-64,ui::A2);
    }
    bool tabs = channel || p.kind == "music" || p.kind == "music_search";
    if (tabs) {
      const K channelTabs[] = {K::Videos,K::ChannelShorts,K::ChannelLive,K::Playlists};
      const K musicTabs[] = {K::Home,K::Charts,K::Mixes};
      const K searchTabs[] = {K::AllResults,K::Videos,K::Channel};
      const K songTabs[] = {K::AllResults,K::Songs,K::Albums,K::Artists};
      int count = channel || p.kind == "music_search" ? 4 : 3; float x = 136;
      float tabY = home ? 88 : p.music ? 124 : 120;
      for (int i = 0; i < count; i++) {
        K key = channel ? channelTabs[i] : p.kind == "music" ? musicTabs[i] : p.kind == "music_search" ? songTabs[i] : searchTabs[i];
        bool active = i == p.tabSel, focus = contentFocus && active && p.zone == 1;
        if (p.music) {
          float w = gfx::textWidth(g, ui::F_CARD, tr(key)) + 36;
          if (focus) gfx::rect(g, x - 3, tabY - 3, w + 6, 44, ui::A1, 12);
          gfx::rect(g, x, tabY, w, 38, active ? ui::TEXT : ui::alpha(rgb(0xffffff), 0.1f), 10);
          gfx::text(g, ui::F_CARD, tr(key), x + w / 2, tabY + 9, active ? ui::INK : ui::TEXT, 1);
          x += w + 10;
          continue;
        }
        float w = gfx::textWidth(g, ui::F_KEY, tr(key)) + 40;
        gfx::rect(g, x, tabY, w, 42, focus ? ui::TEXT : active ? ui::SURFACE2 : ui::BG, 23);
        gfx::text(g, ui::F_KEY, tr(key), x + w / 2, tabY + 11, focus ? ui::INK : ui::TEXT, 1);
        if (active && !focus) gfx::hgrad(g, x + 20, tabY + 43, w - 40, 3, ui::A1, ui::A2, 1.5f);
        x += w + 14;
      }
    }
    float top = p.kind == "library" ? 120 : p.kind=="search" ? 210 : p.music ? (tabs ? 190 : 160) : 178;
    if (p.kind == "subscriptions" && !p.channels.empty()) {
      int channelCount=ui::narrow ? 4 : ui::large ? 5 : 7;
      int first = std::max(0, p.channelSel-channelCount+1);
      for (int c = first; c < std::min(first+channelCount, (int)p.channels.size()); c++) {
        float x = 136 + (c - first) * 154; const auto& item = p.channels[(size_t)c];
        bool f = contentFocus && p.zone == 2 && c == p.channelSel;
        if (f) gfx::rect(g, x - 5, 166 - 5, 106, 106, ui::TEXT, 53);
        artwork(g, thumbs, worker, item.image, frame, x, 166, 96, 96, true, true);
        gfx::text(g, ui::F_CHAN, item.byline, x, 276, f ? ui::TEXT : ui::MUTED);
      }
      top = 342;
    }
    int cols=p.columns(); float cw=std::floor((ui::W-200-(cols-1)*24)/cols), art=p.music ? std::min(cw,246.f) : cw, h=p.music ? art : cw*9/16, rowH=h+(p.kind=="library" ? 28 : ui::large ? 114 : 100);
    p.grid(cols,hideShorts);
    float shortW=std::min(cw*.5f,112.f), shortH=shortW*16/9, shortHeading=std::max(30.f,g.fonts[ui::F_KEY].lineH+8), shortRowH=shortHeading+shortH+(ui::large ? 124 : 100);
    float want = 0;
    if (p.zone == 3) for (int row=0; row<p.gridRow(); ++row) want += p.rows[row].shorts ? shortRowH : rowH;
    p.scroll += (want - p.scroll) * 0.24f;
    if (home) {
      // Music360: dos estanterías con las tarjetas de M360; el foco es un velo claro con borde blanco en la portada.
      const float art = homeArt(), gap = 20, shelfH = art + (ui::large ? 108 : 92);
      const float cardTitle = g.fonts[ui::F_CARD].lineH, cardSub = g.fonts[ui::F_SMALL].lineH;
      int shelfCount = 2, shelfColumns = std::max(3, (int)((ui::W - 136 - 24 + gap) / (art + gap)));
      int firstShelf = std::max(0, p.shelf-shelfCount+1);
      for (int row = firstShelf; row < std::min(firstShelf+shelfCount, (int)p.shelves.size()); row++) {
        const auto& shelf = p.shelves[row];
        float y = 142 + (row-firstShelf)*shelfH, ay = y + 40;
        gfx::text(g, ui::F_H2, shelf.title, 136, y, ui::TEXT);
        int first = std::max(shelf.first, shelf.selected-shelfColumns+1);
        if (first > shelf.first) gfx::text(g, ui::F_H2, "<", ui::W-96, y, ui::MUTED, 1);
        if (first + shelfColumns < shelf.end) gfx::text(g, ui::F_H2, ">", ui::W-64, y, ui::TEXT, 1);
        for (int i = first; i < std::min(shelf.end, first+shelfColumns); i++) {
          const auto& item = p.items[i]; float x = 136 + (i - first) * (art + gap);
          bool f = contentFocus && p.zone == 3 && i == p.sel;
          if (f) {
            gfx::rect(g, x - 8, ay - 8, art + 16, art + 24 + cardTitle + cardSub, ui::alpha(rgb(0xffffff), 0.1f), 12);
            gfx::rect(g, x - 3, ay - 3, art + 6, art + 6, ui::TEXT, 10);
          }
          artwork(g, thumbs, worker, item.image, frame, x, ay, art, art, true);
          memberBadge(g, item.members, lang, x + 5, ay + 5);
          gfx::textBox(g, ui::F_CARD, item.titleLines[0], x, ay + art + 8, art, ui::TEXT);
          gfx::textBox(g, ui::F_SMALL, item.byline, x, ay + art + 10 + cardTitle, art, ui::MUTED);
        }
      }
    } else {
    float rowY = top-p.scroll;
    for (const auto& row : p.rows) {
      float y=rowY, artW=row.shorts ? shortW : art, artH=row.shorts ? shortH : h;
      rowY += row.shorts ? shortRowH : rowH;
      if (y < top-2 || y >= 646) continue;
      if (p.kind == "library" && !row.shorts && y+h > 656) continue;
      int first=0, visible=(int)row.items.size();
      if (row.shorts) {
        if (y+g.fonts[ui::F_KEY].lineH <= 646) gfx::text(g,ui::F_KEY,tr(K::ChannelShorts),136,y,ui::TEXT);
        y+=shortHeading;
        visible=std::max(1,(int)((ui::W-200+24)/(shortW+24)));
        int selected=p.gridRow()>=0 && p.rows[p.gridRow()].shorts ? p.gridPosition() : p.shortColumn;
        first=std::clamp(selected-visible+1,0,std::max(0,(int)row.items.size()-visible));
      }
      for (int col=first; col<std::min((int)row.items.size(),first+visible); ++col) {
      int i=row.items[col];
      const auto& item = p.items[i];
      float x = 136 + (col-first) * ((row.shorts ? shortW : cw) + 24);
      bool f = contentFocus && p.zone == 3 && (int)i == p.sel;
      if (f && y-5 < 646) gfx::rect(g, x - 5, y - 5, artW + 10, std::min(artH+10,646-y+5), ui::TEXT, 12);
      artwork(g, thumbs, worker, item.image, frame, x, y, artW, artH, p.music || item.type == "channel" || item.type == "artist", item.type == "channel" || item.type == "artist", p.direct, row.shorts, 646);
      if (y+7+(ui::large ? std::max(36.f,g.fonts[ui::F_TINY].size+8) : 20) <= 646) memberBadge(g, item.members, lang, x + 7, y + 7);
      const auto* saved=local && (!signedIn || p.kind=="local_later" || p.kind=="local_history")?local::Library::find(local->history,item.id):nullptr;
      double pos=saved?saved->position:0,duration=saved?saved->duration:item.duration;
      if(item.type=="video" && pos>0 && duration>0 && y+artH <= 646){gfx::rect(g,x+4,y+artH-6,artW-8,4,ui::SURFACE2,2);gfx::rect(g,x+4,y+artH-6,(artW-8)*float(std::clamp(pos/duration,0.0,1.0)),4,ui::A1,2);}
      if (p.kind == "library" && !row.shorts) {
        gfx::vgrad(g, x, y, art, h, {0,0,0,0}, {0,0,0,0.94f}, 12);
        float labelY = y + h - 12 - 27 * item.titleLines.size();
        for (const auto& line : item.titleLines) { gfx::textBox(g, ui::F_KEY, line, x + 12, labelY, art-24, ui::TEXT); labelY += 27; }
        continue;
      }
      if (item.image.empty()) {
        K k = item.type == "history" ? K::History : item.type == "later" ? K::WatchLater : item.type == "mixes" ? K::Mixes : K::Playlists;
        if (y+h/2-12+g.fonts[ui::F_H2].lineH <= 646) gfx::text(g, ui::F_H2, gfx::ellipsize(g, ui::F_H2, tr(k), art - 32), x + 16, y + h / 2 - 12, ui::MUTED);
      }
      float ty = y + artH + 16, textW=row.shorts ? shortW : cw;
      int titleFont=row.shorts ? ui::F_SMALL : ui::F_KEY, bylineFont=row.shorts ? ui::F_TINY : ui::F_CHAN;
      for (const auto& line : item.titleLines) {
        if (ty+g.fonts[titleFont].lineH <= 646) gfx::textBox(g, titleFont, line, x, ty, textW, ui::TEXT);
        ty += ui::large ? 34 : 27;
      }
      if (ty+4+g.fonts[bylineFont].lineH <= 646) gfx::textBox(g, bylineFont, item.byline, x, ty + 4, textW, ui::MUTED);
      }
    }
    }
    if ((home ? p.items.empty() : p.rows.empty()) && !p.loading && !p.more) {
      std::string msg = !p.error.empty() ? p.error : tr(channel && p.tab == "live" ? K::NoLive : K::Empty);
      float y = top + 42;
      for (const auto& line : gfx::wrap(g, ui::F_H2, msg, ui::W-200, 3)) { gfx::textBox(g, ui::F_H2, line, 136, y, ui::W-200, ui::MUTED); y += 34; }
    }
    gfx::rect(g, 96, 646, ui::W-96, 74, ui::BG);
    if (p.loading) { spinner(g, ui::W-64, 146, 12, now / 1000.0); gfx::text(g, ui::F_CHAN, tr(p.offset ? K::MoreLoading : K::Loading), ui::W-324, 130, ui::MUTED); }
    float hx = hint(g, 136, 676, "A", XA, tr(p.zone == 0 ? channel ? p.subscribed ? K::Subscribed : K::Subscribe : playlist ? K::PlayAll : K::Open : K::Open));
    hx = hint(g, hx, 676, "B", XB, tr(K::Back));
    bool videoMenu=p.zone == 3 && (home ? !p.items.empty() : !p.rows.empty()) && p.sel < (int)p.items.size() && p.items[(size_t)p.sel].type == "video";
    // Reserva a dica de salvar no rodapé curto; X/Y continuam disponíveis.
    if (!videoMenu || (!ui::narrow && !ui::large)) {
      hx = hint(g, hx, 676, "X", XX, tr(K::Refresh));
      hx = hint(g, hx, 676, "Y", XY, tr(K::Search));
    }
    if (videoMenu) hint(g, hx, 676, "Menu", XG, tr(K::MoreOptions));
  }
  void drawMenu(gfx::Gfx& g, i18n::Lang lang) {
    auto tr = [&](K k) { return i18n::get(lang, k); };
    gfx::rect(g, 0, 0, ui::W, 720, {0,0,0,0.8f});
    float left=(ui::W-740)/2;
    gfx::rect(g, left, 150, 740, 480, ui::SURFACE, 28);
    gfx::text(g, ui::F_BIG, tr(K::CardMenu), left+38, 180, ui::TEXT);
    gfx::text(g, ui::F_KEY, gfx::ellipsize(g, ui::F_KEY, menuItem.title, 662), left+38, 235, ui::TEXT);
    gfx::text(g, ui::F_CHAN, gfx::ellipsize(g, ui::F_CHAN, menuItem.channel + " · " + fmtTime(menuItem.duration), 662), left+38, 272, ui::MUTED);
    const K keys[] = {K::GoChannel, !signedIn ? (local && local->contains(menuItem.id) ? K::RemoveLocalLater : K::LocalLater) : K::WatchLater, K::Radio, local && local->contains(menuItem.id) ? K::RemoveLocalLater : K::LocalLater};
    for (int i = 0; i < (signedIn ? 4 : 3); i++) {
      gfx::rect(g, left+34, 320 + i * 60, 672, 50, i == menuSel ? ui::TEXT : ui::SURFACE2, 16);
      gfx::text(g, ui::F_KEY, tr(keys[i]), left+58, 334 + i * 60, i == menuSel ? ui::INK : ui::TEXT);
    }
    float hx = hint(g, left+38, 584, "A", XA, tr(K::Open)); hint(g, hx, 584, "B", XB, tr(K::Back));
  }
  void prepareNow(gfx::Gfx& g, Video& playing, i18n::Lang lang) {
    if (nowId == playing.id) return;
    nowId = playing.id; size_t index = 0; const NavItem* current = nullptr;
    for (size_t i = 0; i < queue.size(); i++) if (queue[i].id == playing.id) { current = &queue[i]; index = i; break; }
    if (current) { playing.title = current->title; playing.channel = current->channel; }
    nowImage = current && !current->image.empty() ? current->image : playing.id;
    nowTitle = gfx::ellipsize(g, ui::F_BIG, playing.title, ui::W-200);
    nowArtist = gfx::ellipsize(g, ui::F_KEY, playing.channel, ui::W-200);
    nowTitleShort = gfx::ellipsize(g, ui::F_LOGO, playing.title, nowCover(true));
    nowArtistShort = gfx::ellipsize(g, ui::F_SMALL, playing.channel, nowCover(true));
    barTitle = gfx::ellipsize(g, ui::F_CARD, playing.title, barText());
    barArtist = gfx::ellipsize(g, ui::F_SMALL, playing.channel, barText());
    nextTitles.clear();
    for (size_t i = index + 1; i < std::min(queue.size(), index + 9); i++) nextTitles.push_back(gfx::ellipsize(g, ui::F_KEY, queue[i].title, ui::W-panelX()-112));
    noLyrics = i18n::get(lang, K::NoLyrics); nowError.clear(); nowErrorKey = K::None;
  }
  // Music360: reproductor de M360. Portada grande al centro; con la letra o la cola abiertas, la portada pasa a la
  // izquierda y el panel ocupa la derecha. Abajo, la barra con portada pequeña, controles, tiempo y progreso.
  static float barText() { return ui::narrow ? 170 : 300; }
  static void sprite(gfx::Gfx& g, icons::PlayerIcon id, float cx, float cy, Color c, bool fill = false) {
    int level = g.scale > 1 ? 1 : 0; const auto& s = icons::PLAYER[level][id];
    float size = s.size / std::max(1.f, g.scale), v = fill ? icons::FILL_Y[level] : icons::REGULAR_Y[level];
    gfx::imagePart(g, iconTex, cx - size / 2, cy - size / 2, size, size, float(s.x) / icons::W, v / icons::H, float(s.x + s.size) / icons::W, (v + s.size) / icons::H, c);
  }
  static void segment(gfx::Gfx& g, float x0, float y0, float x1, float y1, float w, Color c) {
    float dx = x1 - x0, dy = y1 - y0, len = std::max(0.001f, std::sqrt(dx * dx + dy * dy)), nx = -dy / len * w / 2, ny = dx / len * w / 2;
    gfx::triangle(g, x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, c);
    gfx::triangle(g, x0 + nx, y0 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny, c);
  }
  // Barra común del reproductor y de la reproducción en segundo plano: progreso arriba, portada y título a la izquierda.
  void drawBarBase(gfx::Gfx& g, Thumbs& thumbs, Worker& worker, float x0, double pos, double duration, uint64_t frame) {
    const float W = ui::W, barY = 648, cy = 684;
    float fraction = duration > 0 ? (float)std::clamp(pos / duration, 0.0, 1.0) : 0;
    gfx::rect(g, x0, barY, W - x0, 72, rgb(0x0a090b), 0);
    gfx::rect(g, x0, barY - 3, W - x0, 3, ui::alpha(rgb(0xffffff), 0.12f), 0);
    if (fraction > 0) gfx::hgrad(g, x0, barY - 3, std::max(3.f, fraction * (W - x0)), 3, ui::A1, ui::A2, 0);
    artwork(g, thumbs, worker, nowImage, frame, x0 + 28, cy - 24, 48, 48, true);
    gfx::textBox(g, ui::F_CARD, barTitle, x0 + 90, cy - 22, barText(), ui::TEXT);
    gfx::textBox(g, ui::F_SMALL, barArtist, x0 + 90, cy + 2, barText(), ui::MUTED);
  }
  // Música sonando mientras se navega (como M360): la barra queda abajo con sus atajos.
  void drawMini(gfx::Gfx& g, Thumbs& thumbs, Worker& worker, double pos, double duration, bool paused, uint64_t frame, i18n::Lang lang) {
    auto tr = [&](K k) { return i18n::get(lang, k); };
    drawBarBase(g, thumbs, worker, 96, pos, duration, frame);
    float hx = 96 + 90 + barText() + 40;
    hx = hint(g, hx, 672, "X", XX, tr(paused ? K::Resume : K::Pause));
    hx = hint(g, hx, 672, "LB RB", XG, tr(K::Songs));
    hint(g, hx, 672, "View", XG, tr(K::NowPlaying));
    gfx::text(g, ui::F_SMALL, fmtTime(pos) + " / " + fmtTime(duration), ui::W - 40, 684 - g.fonts[ui::F_SMALL].lineH / 2, ui::MUTED, 2);
  }
  static float nowCover(bool panel) { return panel ? (ui::narrow ? 300 : 436) : (ui::narrow ? 340 : 400); }
  static float nowLeft() { return ui::narrow ? 40 : 64; }
  static float panelX() { return nowLeft() + nowCover(true) + (ui::narrow ? 40 : 82); }
  void drawNow(gfx::Gfx& g, Thumbs& thumbs, Worker& worker, const Video& playing, double pos, double duration, bool paused, bool waiting, K error, uint64_t frame, i18n::Lang lang, bool liked = false) {
    (void)playing;
    auto tr = [&](K k) { return i18n::get(lang, k); };
    const float W = ui::W, barY = 648, cy = 684;
    // Fondo: degradado con el color medio de la portada, como el acento de M360. Ampliar la miniatura (320x180)
    // a pantalla completa la pixela, y desenfocar costaría una pasada más de GPU.
    Color tint = rgb(0x3a2a55);
    if (const auto* s = nowImage.empty() ? nullptr : thumbs.get(worker, nowImage, frame, false)) tint = s->avg;
    tint.a = 1;
    gfx::vgrad(g, 0, 0, W, barY, ui::mix(ui::BG, tint, 0.8f), ui::mix(ui::BG, tint, 0.45f), 0);
    // Manchas de luz con círculos concéntricos muy transparentes: parecen difuminadas sin una pasada de desenfoque.
    Color glowTint = ui::mix(tint, rgb(0xffffff), 0.3f);
    for (int k = 0; k < 16; k++) circle(g, W * 0.7f, 250, 440 - k * 26, ui::alpha(glowTint, 0.022f));
    for (int k = 0; k < 12; k++) circle(g, W * 0.12f, barY + 40, 380 - k * 30, ui::alpha(ui::mix(tint, rgb(0x000000), 0.3f), 0.035f));
    gfx::vgrad(g, 0, barY - 160, W, 160, ui::alpha(ui::BG, 0), ui::alpha(ui::BG, 0.55f));
    float hx = hint(g, 40, 24, "B", XB, tr(K::Back));
    hint(g, hx, 24, tr(K::BtnHorizontal), XG, tr(K::ChooseRow));

    if (error != nowErrorKey) { nowErrorKey = error; nowError = error == K::None ? "" : gfx::ellipsize(g, ui::F_KEY, tr(error), W-200); }
    const std::string& status = error != K::None ? nowError : waiting ? std::string(tr(K::Loading)) : std::string();
    bool lyricsShown = lyricsOpen && (!syncedLines.empty() || !lyricLines.empty());
    bool panel = queueOpen || lyricsShown;
    if (!panel) {
      float c = nowCover(false), x = (W - c) / 2, y = 74;
      artwork(g, thumbs, worker, nowImage, frame, x, y, c, c, true);
      gfx::text(g, ui::F_BIG, nowTitle, W / 2, y + c + 20, ui::TEXT, 1);
      gfx::text(g, ui::F_KEY, nowArtist, W / 2, y + c + 66, ui::MUTED, 1);
      if (!status.empty()) gfx::text(g, ui::F_KEY, status, W / 2, y + c + 100, ui::A1, 1);
    } else {
      float c = nowCover(true), x = nowLeft(), y = 88, px = panelX(), pw = W - px - 48;
      gfx::rect(g, x + 4, y + 12, c, c, ui::alpha(rgb(0x000000), 0.35f), 14);
      artwork(g, thumbs, worker, nowImage, frame, x, y, c, c, true);
      gfx::textBox(g, ui::F_LOGO, nowTitleShort, x, y + c + 20, c, ui::TEXT);
      gfx::textBox(g, ui::F_SMALL, nowArtistShort, x, y + c + 58, c, ui::alpha(ui::TEXT, 0.7f));
      if (!status.empty()) gfx::textBox(g, ui::F_KEY, status, x, y + c + 86, c, ui::A1);
      else if (lyricsShown && !queueOpen && !lyricsSource.empty())
        gfx::text(g, ui::F_TINY, std::string(tr(K::LyricsFrom)) + lyricsSource, x, y + c + 90, ui::FAINT);
      const float lh = g.fonts[lyricFont()].lineH, top0 = 96, bottom = barY - 24;
      // Se desvanece cerca de los bordes de la zona de la letra, como en M360.
      auto edge = [&](float top, float h) {
        float a = 1;
        if (top < top0) a *= std::clamp((top - top0 + 60) / 60, 0.f, 1.f);
        if (top + h > bottom - 50) a *= std::clamp((bottom - top - h) / 50, 0.f, 1.f);
        return a;
      };
      if (queueOpen) {
        gfx::text(g, ui::F_H2, tr(K::Queue), px, y, ui::TEXT);
        if (nextTitles.empty()) gfx::text(g, ui::F_KEY, tr(K::Empty), px, y + 52, ui::MUTED);
        for (size_t n = 0; n < nextTitles.size(); n++) {
          float ry = y + 52 + n * 54;
          gfx::rect(g, px - 12, ry - 10, pw + 24, 46, ui::alpha(rgb(0xffffff), n % 2 ? 0.0f : 0.04f), 10);
          gfx::text(g, ui::F_CHAN, std::to_string(n + 1), px + 6, ry + 3, ui::A1);
          gfx::textBox(g, ui::F_KEY, nextTitles[n], px + 48, ry, pw - 48, ui::TEXT);
        }
      } else if (!syncedLines.empty()) {
        // Como Better Lyrics: el verso que suena en blanco y se va encendiendo sílaba a sílaba con un brillo suave;
        // la letra se desliza hacia él. Los ya cantados quedan más tenues que los que vienen.
        const int font = lyricFont(); const float vh = g.fonts[font].lineH;
        int cur = lyrics::current(syncedLines, pos);
        float target = cur > 0 ? std::max(0.f, syncedTop[(size_t)cur] - 120) : 0;
        lyricOffset += (target - lyricOffset) * 0.15f;
        for (size_t i = 0; i < syncedLines.size(); i++) {
          float top = top0 + syncedTop[i] - lyricOffset, h = float(syncedRowCount[i]) * vh;
          if (top + h < top0 - 10) continue;
          if (top > bottom) break;
          bool now = (int)i == cur;
          float a = now ? 1.f : ((int)i < cur ? 0.3f : 0.45f) * edge(top, h);
          if (a <= 0.01f) continue;
          if (syncedPieces[i].empty()) for (int k = 0; k < 3; k++) circle(g, px + 10 + k * 26, top + vh / 2, 6, ui::alpha(ui::TEXT, now ? 0.9f : a));
          for (const auto& pc : syncedPieces[i]) {
            float tx = px + pc.x, ty = top + pc.row * vh;
            if (!now) { gfx::text(g, font, pc.text, tx, ty, ui::alpha(ui::TEXT, a)); continue; }
            double fill = pc.end > pc.at ? (pos - pc.at) / (pc.end - pc.at) : pos >= pc.at ? 1 : -1;
            if (fill >= 1) {
              for (const auto& o : {std::pair<float,float>{-2, 0}, {2, 0}, {0, -2}, {0, 2}}) gfx::text(g, font, pc.text, tx + o.first, ty + o.second, ui::alpha(rgb(0xffffff), 0.1f));
              gfx::text(g, font, pc.text, tx, ty, rgb(0xffffff));
            } else gfx::text(g, font, pc.text, tx, ty, ui::alpha(ui::TEXT, 0.45f + 0.55f * (float)std::clamp(fill, 0.0, 1.0)));
          }
        }
      } else {
        // Sin tiempos: se desplaza con ↑/↓.
        float ly = top0;
        for (size_t i = lyricScroll; i < std::min(lyricLines.size(), (size_t)lyricScroll + lyricRows()) && ly + lh <= bottom; i++) {
          gfx::text(g, lyricFont(), lyricLines[i], px, ly, ui::alpha(ui::TEXT, 0.85f * edge(ly, lh))); ly += lh + 4;
        }
      }
    }

    // Barra inferior
    drawBarBase(g, thumbs, worker, 0, pos, duration, frame);
    auto control = [&](int index, float x, bool on, auto&& shape) {
      bool f = nowSel == index;
      if (f) circle(g, x, cy, 22, ui::TEXT);
      shape(x, f ? ui::INK : on ? ui::A1 : ui::TEXT);
    };
    // 0 me gusta, 1 aleatorio, 2 anterior, 3 reproducir/pausa, 4 siguiente, 5 repetir, 6 letra, 7 cola:
    // el orden de izquierda a derecha es el de ←/→.
    control(0, 90 + barText() + 30, liked, [&](float x, Color c) { sprite(g, icons::THUMBS_UP, x, cy, c, liked); });
    control(1, W / 2 - 144, shuffle, [&](float x, Color c) {
      segment(g, x - 10, cy - 7, x + 6, cy + 7, 2.5f, c); segment(g, x - 10, cy + 7, x + 6, cy - 7, 2.5f, c);
      gfx::triangle(g, x + 5, cy - 11, x + 11, cy - 7, x + 5, cy - 3, c); gfx::triangle(g, x + 5, cy + 3, x + 11, cy + 7, x + 5, cy + 11, c);
    });
    control(2, W / 2 - 72, false, [&](float x, Color c) {
      gfx::triangle(g, x + 9, cy - 9, x + 9, cy + 9, x - 5, cy, c); gfx::rect(g, x - 8, cy - 9, 3, 18, c, 1);
    });
    float playX = W / 2;
    if (nowSel == 3) circle(g, playX, cy, 31, ui::A1);
    circle(g, playX, cy, 27, ui::TEXT);
    if (paused) gfx::triangle(g, playX - 7, cy - 11, playX - 7, cy + 11, playX + 12, cy, ui::INK);
    else { gfx::rect(g, playX - 9, cy - 10, 6, 20, ui::INK, 2); gfx::rect(g, playX + 3, cy - 10, 6, 20, ui::INK, 2); }
    control(4, W / 2 + 72, false, [&](float x, Color c) {
      gfx::triangle(g, x - 9, cy - 9, x - 9, cy + 9, x + 5, cy, c); gfx::rect(g, x + 5, cy - 9, 3, 18, c, 1);
    });
    control(5, W / 2 + 144, repeat != 0, [&](float x, Color c) {
      sprite(g, icons::REPEAT, x, cy, c);
      if (repeat == 2) gfx::text(g, ui::F_TINY, "1", x + 11, cy - 16, c, 1);
    });
    control(6, W - 108, lyricsOpen, [&](float x, Color c) {
      gfx::rect(g, x - 10, cy - 8, 20, 3, c, 1.5f); gfx::rect(g, x - 10, cy - 1, 14, 3, c, 1.5f); gfx::rect(g, x - 10, cy + 6, 17, 3, c, 1.5f);
    });
    control(7, W - 56, queueOpen, [&](float x, Color c) {
      gfx::rect(g, x - 11, cy - 8, 14, 3, c, 1.5f); gfx::rect(g, x - 11, cy - 2, 14, 3, c, 1.5f); gfx::rect(g, x - 11, cy + 4, 8, 3, c, 1.5f);
      gfx::triangle(g, x + 4, cy + 1, x + 4, cy + 10, x + 11, cy + 5.5f, c);
    });
    gfx::text(g, ui::F_SMALL, fmtTime(pos) + " / " + fmtTime(duration), W - 146, cy - g.fonts[ui::F_SMALL].lineH / 2, ui::MUTED, 2);
  }
  static int lyricRows() { return 13; }
};
