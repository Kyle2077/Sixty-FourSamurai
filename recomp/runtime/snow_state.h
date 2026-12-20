#pragma once
namespace snowbank {
constexpr int side=1024;
struct Sample {unsigned char coverage,depth;};
struct Track {unsigned char packed,rim;};
inline Sample source[side*side]{};
inline Track marks[side*side]{};
inline unsigned revision=0;
// Union all contacts since the renderer last consumed the CPU marks.
// Bounds are exclusive on the right and bottom, like D3D11_BOX.
struct Changes {
    int left=side,top=side,right=0,bottom=0;
    void include(int x,int y,int radius){
        if(x-radius<left)left=x<radius?0:x-radius;
        if(y-radius<top)top=y<radius?0:y-radius;
        if(x+radius+1>right)right=x+radius>=side?side:x+radius+1;
        if(y+radius+1>bottom)bottom=y+radius>=side?side:y+radius+1;
    }
};
inline Changes changes;
bool loadSamples();
// Set once before the line workers split the HD overlay. The arcade
// picture keeps its own weather layer.
inline bool snowfall=false;
inline unsigned weatherTicks=0;
}
