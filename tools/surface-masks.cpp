// Compile floor outlines into horizontal spans in the last, already-read
// sector of each staged MAP or TFS. No new sectors, CLUTs or texture pages.
#include "../src/IceSurface.hpp"
#include <algorithm>
#include <cstdio>
#include <functional>
#include <fstream>
#include <iterator>
#include <vector>
#include <cmath>

using Bytes = std::vector<unsigned char>;
static Bytes read(const char* path)
{
    std::ifstream f(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}
static bool rug(int x, int y, int w, int h)
{
    return std::abs(7*x-4*y) <= 8*w && std::abs(4*x+7*y) <= 8*h;
}
// Dragon Eye Lake. Trace the dark wet-sand seam on MAYO10, inland
// from the cast boundary. Keep the fishing bank in map coordinates.
// MAYO10 has a sparse last row filled by animated water, not TFS pixels.
struct Point { int axis, edge; };
static int boundary(const Point* p, int axis)
{
    while (axis > p[1].axis) ++p;
    return p->edge + (axis-p->axis)*(p[1].edge-p->edge)/(p[1].axis-p->axis);
}
static bool water(int map, int x, int y)
{
    static constexpr Point beach[] = {
        {0,286},{44,286},{59,271},{108,268},{123,257},{132,205},{155,192},{195,188},
        {242,204},{270,206},{328,226},{447,226},{493,230},{565,252},{602,260},{626,272},
        {652,291},{674,295},{711,294},{716,312},{758,324},{768,324}
    };
    static constexpr Point bank[] = {
        {133,768},{141,692},{151,692},{176,766},{197,871},{205,889},{256,911}
    };
    if (map == 8) return y >= boundary(beach,x);
    return y >= 76 && x < 1069 && (y < 134 || x <= boundary(bank,y));
}
// Conservative outlines in background pixels. Canyon collision tiles can
// cross a cliff edge, and the walkable bridge is narrower than its grid.
struct Vertex { int x, y; };
template<size_t N>
static bool inside(const Vertex (&polygon)[N], int x, int y)
{
    bool hit = false;
    auto a = polygon[N-1];
    for (auto b : polygon) {
        if ((a.y > y) != (b.y > y) && x < a.x + (y-a.y)*(b.x-a.x)/double(b.y-a.y)) hit = !hit;
        a = b;
    }
    return hit;
}

static bool canyon(int map, int x, int y)
{
    static constexpr Vertex entrance[] = {
        {0,128},{61,89},{194,70},{238,76},{245,94},{292,107},{316,131},
        {298,148},{378,164},{391,154},{430,174},{467,239},{519,266},{492,432},
        {515,673},{564,719},{564,768},{183,768},{180,620},{212,521},{166,480},
        {122,426},{103,363},{92,296},{58,262},{46,212},{0,187},
    };
    static constexpr Vertex north[] = {
        {327,0},{367,0},{355,27},{376,47},{390,118},{377,143},{330,137},
        {311,90},{269,48},{296,28},{312,27},
    };
    static constexpr Vertex upper[] = {
        {322,138},{357,121},{485,290},{435,309},
    };
    static constexpr Vertex middle[] = {
        {383,345},{410,303},{435,304},{479,285},{549,294},{583,314},{599,381},
        {596,410},{603,462},{573,495},{480,487},{422,449},{389,402},
    };
    static constexpr Vertex lower[] = {
        {281,471},{419,407},{451,458},{311,519},
    };
    static constexpr Vertex south[] = {
        {63,526},{93,484},{155,440},{229,443},{272,466},{311,521},{287,624},
        {206,707},{163,722},{77,685},{63,640},{87,584},
    };
    static constexpr Vertex exit[] = {
        {81,672},{154,704},{117,768},{46,768},
    };
    static constexpr Vertex three[] = {
        {84,279},{149,231},{218,241},{245,279},{392,292},{443,256},{545,259},
        {536,282},{587,300},{609,337},{578,360},{501,376},{546,424},{549,447},
        {490,482},{388,517},{302,514},{258,466},{262,430},{306,400},{314,350},
        {234,318},{193,328},{97,318},
    };
    if (map == 36) return inside(entrance,x,y);
    if (map == 129) return inside(three,x,y);
    return inside(north,x,y) || inside(upper,x,y) || inside(middle,x,y) ||
           inside(lower,x,y) || inside(south,x,y) || inside(exit,x,y);
}

#include "floor-outlines.inc"

// Classify cell centers only for the floor finish. These bounds never
// authorize an extra pixel of shadow outside the strict receiver outline.
static bool carpet(int map, int x, int y)
{
    static constexpr Vertex stairs[] = {
        {351,126},{416,126},{427,390},{446,565},{320,565},{338,390},
    };
    static constexpr Vertex hall[] = {{99,327},{243,296},{500,448},{295,550}};
    static constexpr Vertex hearth[] = {{205,310},{418,310},{472,481},{141,481}};
    static constexpr Vertex side[] = {{155,357},{407,302},{495,423},{191,505}};
    switch (map) {
        case 52: case 53: return inside(stairs,x,y);
        case 55: return inside(hall,x,y);
        case 59: return inside(hearth,x,y);
        case 62: {
            double u = (x - 374) / 130.0, v = (y - 420) / 79.0;
            return u*u + v*v <= 1;
        }
        case 63: return inside(side,x,y);
        default: return false;
    }
}

static bool floorPixel(int id, int x, int y, int r, int g, int b)
{
    switch (id) {
        case 6: return water(id,x,y) && b > r && b >= g;
        case 8: return b > r && b >= g;
        // Tropical Jungle and Coela Point. Only the blue water, never sand.
        case 5: return g > r && g > b && b >= 14 && y >= 160 && x > 170;
        case 11: return g > r && b >= r-1 && r <= 21 && x < 300 && y > 170;
        case 12: return g > r && b >= r-1 && y > 230 && x < 750;
        case 92: return y >= 224 && x > 82 && x < 301;
        case 94: return b > r+1 && b < 30 && x < 535 && y > 146 && y < 307;
        case 97: return y > 92 && y < 382 && x < 550;
        case 98: return x >= 64 && x < 345 && y > 48 && y < 864;
        case 99: return y >= 68 && (x > 210 || y < 420) && x+y < 1150;
        case 100: return std::abs(x + y - 646) < 84 && y > 80 && y < 648;
        case 101: return (x >= 300 && x < 470 && y < 545) ||
                         (x > 20 && x < 750 && ((y > 58 && y < 153) || (y > 250 && y < 366)));
        case 102: return x > 24 && x < 354 && y > 40 && y < 481 && b < 31;
        case 103: return (y > 100 && y < 202 && x > 215 && x < 732) ||
                         (x > 200 && x < 370 && y > 110 && y < 610) ||
                         (y > 438 && y < 612 && x > 24 && x < 720);
        case 104: return y > 88 && y < 622 && std::abs(x-384) < 247+y/8;
        case 132: return y > 288 && r >= 19 && b >= r && g >= r && (b > r || y > 340);
        case 133: return r >= 19 && b >= r &&
                         !rug(x-442,y-360,34,41) && !rug(x-750,y-361,43,32);
        case 134: return y >= 177 && x > 300 && r >= 19 && b >= r &&
                         !(x >= 555 && x < 665 && y < 197);
        case 135: return r >= 19 && b >= r;
        case 136: return y < 576 && std::abs(x-192) < (y < 234 ? 98 : 130);
        case 137: return y > 44 && y < 226 && x > 60 && x < 330 &&
                         !rug(x-146,y-151,25,17) && !rug(x-172,y-104,20,11) &&
                         !(x>164 && x<245 && y>96 && y<157) && !(x>=224 && x<305 && y<110);
        // Factory glass and smooth metal. Exclude catwalk grating and voids.
        case 158: return (y >= 222 && y < 550 && x >= 222 && x < 418) ||
                         (x > 35 && x < 614 && y > 194 && y < 616 &&
                          (x < 222 || x >= 418 || y >= 550) && r >= 2 && r <= 8 && std::abs(r-b) <= 1);
        case 159: case 160: return x > 55 && x < 548 && y > 94 && y < 680 && r>=4 && r<18 && std::abs(r-b)<3;
        case 161: return y>85 && y<465 && r>=4 && r<19 && std::abs(r-b)<3;
        case 162: return y>30 && x>56 && x<524 && r>=4 && r<19 && std::abs(r-b)<3;
        case 235: return y > 112 && b > 22 && g > 16 &&
                         ((x-169)*(x-169) + 5*(y-155)*(y-155) < 17800 ||
                          (x > 88 && x < 215 && y >= 165) || (x >= 280 && y > 146 && y < 174));
    }
    return false;
}

#include "floor-atlas.inc"
#include "floor-fit.inc"

// Each endpoint is a Q11.8 pixel coordinate and signed Q5.8 slope.
// Intersect allowed slopes between all pairs of rows. A fit cannot
// cross a neighbouring edge or collapse an interval, even on thin strips.
static int floorDivide(int value, int divisor)
{
    return value >= 0 ? value / divisor : -1 - (-value - 1) / divisor;
}

static Bytes vectors(const Rows& rows, int w, int error)
{
    int h = rows.size();
    auto lower = rows, upper = rows;
    for (int y = 0; y < h; ++y) {
        const auto& e = rows[y];
        for (size_t j = 0; j < e.size(); ++j) {
            int bias = std::min(error/3,3);
            int l = j ? (e[j-1]+e[j])/2+1 : 0;
            int r = j+1 < e.size() ? (e[j]+e[j+1])/2 : w;
            lower[y][j] = std::max(e[j]-error-(j%2 ? -bias : bias),l)*256;
            upper[y][j] = std::min(e[j]+error+(j%2 ? bias : -bias),r)*256 + 255;
        }
    }
    Bytes bytes{0,0,1,0};
    for (int top = 0; top < h;) {
        int n = rows[top].size();
        if (n > 62) return {};
        Edges lo(n,-4096), hi(n,4095);
        int end = top + 1;
        for (; end < h && end-top < 255 && int(rows[end].size()) == n; ++end) {
            auto low = lo, high = hi;
            bool valid = true;
            for (int j = 0; j < n && valid; ++j) {
                for (int k = top; k < end; ++k) {
                    low[j] = std::max(low[j], -floorDivide(upper[k][j]-lower[end][j],end-k));
                    high[j] = std::min(high[j], floorDivide(upper[end][j]-lower[k][j],end-k));
                }
                valid = low[j] <= high[j];
            }
            if (!valid) break;
            lo.swap(low);
            hi.swap(high);
        }
        bytes.push_back(top & 255);
        bytes.push_back(top >> 8);
        bytes.push_back(end - top);
        bytes.push_back(n*4);
        for (int j = 0; j < n; ++j) {
            int step = end == top + 1 ? 0 : (rows[end-1][j]-rows[top][j])*256/(end-top-1);
            step = std::clamp(step,lo[j],hi[j]);
            int a = lower[top][j], b = upper[top][j];
            for (int k = top + 1; k < end; ++k) {
                a = std::max(a, lower[k][j] - (k-top)*step);
                b = std::min(b, upper[k][j] - (k-top)*step);
            }
            int origin = 0;
            for (int k = top; k < end; ++k) origin += rows[k][j]*256 - (k-top)*step;
            if (a > b) return {};
            int base = std::clamp(origin / (end-top) + 128,a,b);
            if (base >= (1<<19)) return {};
            unsigned packed = (unsigned(base) << 13) | (step & 0x1fff);
            for (int i = 0; i < 4; ++i) bytes.push_back(packed >> (8*i));
        }
        top = end;
    }
    return bytes;
}

// Four-pixel X units except the 1024-wide shore, which needs eight.
// Repeated rows share a single span list. Omit isolated palette noise.
static Bytes encode(int map, const Bytes& bg, int w, int h, int step)
{
    const int dx=w>=1024 ? 8 : 4;
    Bytes result{0,0,(unsigned char)step,(unsigned char)dx}, prev;
    int last=-1;
    bool any = false;
    const bool strict = IceSurface::fishing(map);
    for (int y=0;y<h;y+=step) {
        Bytes row;
        int start=-1;
        for (int x=0;x<=w;x+=dx) {
            int hits=0;
            if (x<w) for (int j=y; j<std::min(h,y+step); ++j)
                for (int k=x;k<x+dx;++k) {
                    int tile = j/128*bg[0]+k/128;
                    if (map == 8) {
                        // Only the western two columns contain submerged pipes.
                        // Below the beach, use the actual blue water around them.
                        if (k >= 256 || j < (k < 130 ? 236 : 300)) {
                            hits += water(map,k,j);
                            continue;
                        }
                        // Three missing tiles in row four precede the last row.
                        if (j >= 512) tile -= 3;
                    }
                    int off=12+bg[4]*512+tile*16388+(j%128)*128+k%128;
                    int p=8+2*bg.at(off);
                    int c=bg.at(p)+256*bg.at(p+1);
                    hits+=floorPixel(map,k,j,c&31,(c>>5)&31,(c>>10)&31);
                }
            // Avoid even a partial cell of overdraw on the rusty bucket.
            if (strict ? hits==dx*step : hits*2>dx*step) {
                if (start<0) start=x;
            } else if (start>=0) {
                if (x-start>=12) {
                    if (!strict && !row.empty() && row.back()*dx+4>=start) row.pop_back();
                    else row.push_back(start/dx);
                    row.push_back(x/dx);
                }
                start=-1;
            }
        }
        any |= !row.empty();
        if (last>=0 && row==prev) ++result[last];
        else {
            last=result.size();result.push_back(1);result.push_back(row.size());
            result.insert(result.end(),row.begin(),row.end());prev=row;
        }
    }
    if (!any) return {};
    return result;
}

static void finishMask(Bytes& result, int map, int w, int h)
{
    // Keep the span length and row index unchanged. The loader copies the
    // optional footer into the remaining space of the same bounded cache.
    result[0]=result.size()&255; result[1]=result.size()>>8;
    if (IceSurface::hasCarpet(map)) {
        for (int y = 2; y < h; y += 4) {
            int left = 0, right = 0;
            for (int x = 2; x < w; x += 4) {
                if (!carpet(map,x,y)) continue;
                if (!right) left = x/4;
                right = x/4 + 1;
            }
            result.push_back(left);
            result.push_back(right);
        }
    }
}

#include "manual-edges.inc"

static bool stage(const char* path, const Bytes& bytes)
{
    std::ofstream f(path,std::ios::binary|std::ios::app);
    f.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
    f.close();
    return !!f;
}

int main()
{
    std::ifstream exe("work/DIGIMON/SLUS_010.32",std::ios::binary);
    Bytes locations(32);
    for (int id = 0; id < 256; ++id) {
        if (!IceSurface::fieldMap(id)) continue;
        char name[11]{}, tfs[96], path[96];
        exe.seekg(0x992d4+16*id);exe.read(name,10);
        std::snprintf(tfs,sizeof tfs,"work/DIGIMON/MAP/MAP%d/%s.TFS",id/15+1,name);
        std::snprintf(path,sizeof path,"work/DIGIMON/MAP/MAP%d/%s.MAP",id/15+1,name);
        auto bg=read(tfs), map=read(path);
        if (bg.size() < 8 || map.size() < 10000) return 1;
        int setup = word(map,0);
        int w = word(map,setup+144)*128, h = word(map,setup+148)*128;
        if (w <= 0 || h <= 0 || w > 1280 || h > 1024 || word(map,setup-4)+10000 != map.size())
            return 1;
        Bytes image, centers;
        auto art = artwork(map,bg,w,h,image);
        auto plane = projectPlane(map,w,h,centers);
        if (art.empty() || plane.empty()) return 1;

        // MAYO05 uses bit 15 on nonblack day and night colors. When the
        // dimmed map writes that bit, mask testing rejects the subsequent
        // reflection. All 48 sprites sharing this CLUT are opaque. Leave
        // 0x8000 intact since zero is the transparent texture key.
        if (id == 5) {
            for (int j = 8; j < 8 + bg[4] * 512; j += 2) {
                if (bg[j] || (bg[j + 1] & 0x7F)) bg[j + 1] &= 0x7F;
            }
            std::fstream staged(tfs, std::ios::binary | std::ios::in | std::ios::out);
            staged.seekp(8);
            staged.write(reinterpret_cast<const char*>(bg.data() + 8), bg[4] * 512);
            staged.close();
            if (!staged) return 1;
        }

        size_t a = (-map.size()) & 2047, b = (-bg.size()) & 2047;
        auto material = IceSurface::maskMaterial(id);
        if (material == IceSurface::Material::Ice || material == IceSurface::Material::Water) {
            bool bgFirst = IceSurface::inBackground(id);
            auto& room = bgFirst ? b : a;
            Bytes wet;
            for (int step : {4,6,8,10,12}) {
                wet = encode(id,bg,w,h,step);
                if (wet.empty()) return 1;
                if (wet.size() <= std::min<size_t>(room,IceSurface::capacity)) break;
            }
            if (wet.size() > std::min<size_t>(room,IceSurface::capacity)) return 1;
            finishMask(wet,id,w,h);
            if (!stage(bgFirst ? tfs : path,wet)) return 1;
            room -= wet.size();
        }

        size_t room = std::min<size_t>(IceSurface::floorCapacity,std::max(a,b));
        bool authored = material == IceSurface::Material::Dry;
        bool bridge = id == 36 || id == 39 || id == 127 || id == 129;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                int p = y*w+x;
                plane[p] = authored ? (bridge ? canyon(id,x,y) : receivingFloor(id,x,y))
                                    : plane[p] && (art[p] == 1 || (art[p] == 3 && plane[p] == 1));
            }
        Bytes data;
        int radius = 2, error = authored ? 0 : 1;
        for (;;) {
            auto rows = outline(plane,w,h,radius);
            // A handful of tight sectors cannot represent every narrow
            // stair step. Simplify only the automatic traces here.
            if (error >= 4 && !authored) {
                for (auto& line : rows)
                    for (int j = 0; j+1 < int(line.size());)
                        if (line[j+1]-line[j] < (j%2 ? 2*error : error)) {
                            line.erase(line.begin()+j,line.begin()+j+2);
                            if(j) --j;
                        } else ++j;
            }
            data = vectors(rows,w,error);
            if (!data.empty()) {
                finishMask(data,id,w,h);
                if (data.size() <= room) break;
            }
            if (error >= 16) {
                std::fprintf(stderr,"Floor does not fit %d %s %zu/%zu\n",id,name,data.size(),room);
                return 1;
            }
            ++error;
            // Complex authored gaps get a smaller border instead of smoothing.
            if (authored) radius = 1;
            else radius += 2;
        }
        // The reported radius and tolerance describe the initial fit. Only
        // refine coarse automatic runs. Authored gaps and carpet tails stay intact.
        if (!authored && error >= 4) FloorFit::refine(data,plane,centers,image,bg,w,h,error,id);
        if (!ManualEdges::apply(id,data,centers,w,h,room)) {
            std::fprintf(stderr,"Invalid edge trace for %s (%zu/%zu)\n",name,data.size(),room);
            return 1;
        }
        if (b>a) locations[id/8] |= 1 << (id%8);
        if (!stage(b>a ? tfs : path,data)) return 1;
        std::printf("%s %d %s floor %zu/%zu radius %d error %d\n",name,id,
                    b>a ? "TFS" : "MAP",data.size(),room,radius,error);
    }
    std::ofstream table("compiled/floor-locations.inc");
    for (auto bits : locations) table << int(bits) << ", ";
    table.close();
    return !table;
}
