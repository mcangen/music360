#pragma once
#include <random>
#include "navigation.hpp"

struct MusicNavigation : Navigation {
  bool localQueue = false;
  size_t queueIndex = 0;
  std::string queueStart;
  bool nativePage() const { return !pages.empty() && pages.back().native; }
  void clearLocalQueue() { localQueue = false; ownsQueue = false; queue.clear(); queueStart.clear(); shuffle = false; unshuffled.clear(); }
  // Music360: aleatorio mezcla lo que queda por sonar; al quitarlo vuelve el orden original desde la canción actual.
  std::vector<NavItem> unshuffled;
  void toggleShuffle() {
    if (!localQueue || queue.empty() || queueIndex >= queue.size()) return;
    shuffle = !shuffle;
    if (shuffle) { unshuffled = queue; std::shuffle(queue.begin() + long(queueIndex) + 1, queue.end(), std::mt19937(SDL_GetTicks())); }
    else if (!unshuffled.empty()) {
      std::string id = queue[queueIndex].id; queue = std::move(unshuffled); unshuffled.clear();
      for (size_t i = 0; i < queue.size(); ++i) if (queue[i].id == id) { queueIndex = i; break; }
    }
    nowId.clear();  // rehace la lista de «A continuación»
  }
};
