#pragma once

#include "Engine/Pattern.h"

namespace drumminator {

bool isLegacyGenre (Genre genre);
bool isLegacyFactoryPreset (Genre genre, int preset);
const char* densityName (GrooveDensity density);
const char* factoryPresetName (Genre genre, Section section, int preset);
GrooveDensity presetDensity (Genre genre, Section section, int preset);
int presetTempo (Genre genre, Section section, int preset);
void writeFactoryGroove (Pattern& pattern);

} // namespace drumminator
