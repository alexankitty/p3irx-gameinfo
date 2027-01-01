#pragma once

constexpr int AUTOMATIC = 0;
static constexpr int scales[] = { 0, 100, 125, 150, 175, 200, 250, 300, 400, 500, 600, 700, 800, 1000, 1200 };
constexpr int RESOLUTIONS = sizeof(scales) / sizeof(*scales);
