#include "wheel.h"

// Stub (lượt 1). Triển khai ở giai đoạn 2 theo ARCHITECTURE.md mục 3 (wheel).

void CaseWheel::set_items(std::vector<GameEntry*> items) { items_ = std::move(items); }
bool CaseWheel::spin() { return false; }
void CaseWheel::update(double) {}
void CaseWheel::render(SDL_Renderer*, TTF_Font*) {}
