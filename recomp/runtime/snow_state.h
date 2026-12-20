#pragma once
namespace snowbank {
constexpr int side=1024;
struct Sample {unsigned char coverage,depth;};
struct Track {unsigned char packed,rim;};
inline Sample source[side*side]{};
inline Track marks[side*side]{};
inline unsigned revision=0;
bool loadSamples();
// Set once before the line workers split the HD overlay. The arcade
// picture keeps its own weather layer.
inline bool snowfall=false;
inline unsigned weatherTicks=0;
}
