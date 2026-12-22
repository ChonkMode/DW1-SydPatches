// Refine the most compressed automatic traces without increasing their
// record count. Keep each run and its gaps, and score alternative straight
// lines against both the projected footprint and the static background.
namespace FloorFit
{
    struct Feature
    {
        int r, g, b, texture;
        void add(const Feature& p, int sign)
        {
            r += sign*p.r; g += sign*p.g; b += sign*p.b; texture += sign*p.texture;
        }
    };

    // Local changes in mean colour and texture survive palette noise better
    // than a difference between two individual pixels. Use only the base
    // background, before loading any foreground sprites.
    static std::vector<Feature> features(const Bytes& image, const Bytes& bg, int w)
    {
        Feature palette[256];
        for (int i = 0; i < 256; ++i) {
            int c = bg[8+2*i] + 256*bg[9+2*i];
            palette[i] = {c&31,(c>>5)&31,(c>>10)&31,0};
        }
        std::vector<Feature> samples(image.size());
        for (int i = 0; i < int(image.size()); ++i) {
            auto p = palette[image[i]];
            if (i >= w) {
                auto q = palette[image[i-w]];
                p.texture = std::abs(p.r-q.r)+std::abs(p.g-q.g)+std::abs(p.b-q.b);
            }
            samples[i] = p;
        }
        return samples;
    }

    static int contrast(const std::vector<Feature>& samples, int w, int h, int x, int y, bool vertical = false)
    {
        if (x < 4 || x+4 > w || y < 4 || y+4 > h) return 0;
        int step = vertical ? w : 1;
        Feature delta{};
        for (int j = -2; j <= 2; ++j) {
            int at = y*w+x + j*(vertical ? 1 : w);
            for (int k = 0; k < 4; ++k) {
                delta.add(samples[at+k*step],1);
                delta.add(samples[at-(k+1)*step],-1);
            }
        }
        int color = std::abs(delta.r)+std::abs(delta.g)+std::abs(delta.b);
        return std::min(26,(color + std::abs(delta.texture))/20);
    }

    static void store(Bytes& data, int at, unsigned packed)
    {
        for (int k = 0; k < 4; ++k) data[at+k] = packed >> (8*k);
    }

    static int crossing(unsigned packed, int row)
    {
        int slope = int((packed + 4096) & 8191) - 4096;
        return (int(packed>>13) + row*slope) >> 8;
    }

    static bool scan(const Bytes& data, int p, int row, Bytes& out)
    {
        std::fill(out.begin(),out.end(),0);
        int last = 0;
        for (int i = p+4; i < p+4+data[p+3]; i += 8) {
            int l = crossing(word(data,i),row);
            int r = crossing(word(data,i+4),row);
            if (l < last || l >= r || r > int(out.size())) return false;
            std::fill(out.begin()+l,out.begin()+r,1);
            last = r+1;
        }
        return true;
    }

    // Extending a run must keep each interval connected to itself and
    // keep exactly the same connections across the displaced break.
    static bool linked(const Bytes& data, int i, int a, int j, int b)
    {
        return crossing(word(data,i),a) < crossing(word(data,j+4),b) &&
               crossing(word(data,j),b) < crossing(word(data,i+4),a);
    }

    static bool sameBreak(const Bytes& data, int p, int q, int d)
    {
        int a = data[p+2] - 1;
        for (int i = p+4; i < q; i += 8)
            for (int j = q+4; j < q+4+data[q+3]; j += 8)
                if (linked(data,i,a,j,0) != linked(data,i,a+d,j,d)) return false;
        int run = d > 0 ? p : q;
        int row = d > 0 ? a+d-1 : d;
        for (int i = run+4; i < run+4+data[run+3]; i += 8)
            for (int j = run+4; j < run+4+data[run+3]; j += 8)
                if (linked(data,i,row,j,row+1) != (i == j)) return false;
        return true;
    }

    // Prefer retaining the projected walkable plane. Treat a two-pixel
    // border as neutral so contrast can resolve a small offset in the art.
    static int coverage(const Bytes& plane, const Bytes& centers, int x, int y, int w, int h)
    {
        int k = y*w+x;
        if (centers[k]) return 24;
        if (plane[k]) return 6;
        for (int j = std::max(y-2,0); j <= std::min(y+2,h-1); ++j)
            for (int i = std::max(x-2,0); i <= std::min(x+2,w-1); ++i)
                if (plane[j*w+i]) return 0;
        return -2;
    }

    // TROP01's rail hides the top of the log crossing. The exposed
    // right end changes from green foliage to brown timber. Follow that
    // row across the crossing, leaving the usual two-pixel margin.
    static int deckTop(const std::vector<Feature>& samples, int w)
    {
        for (int y = 197; y <= 209; ++y) {
            int warmth = 0;
            for (int x = 820; x < 836; ++x) {
                const auto& p = samples[y*w+x];
                warmth += p.r-p.g;
            }
            if (warmth > 0) return y-2;
        }
        return -1;
    }

    // Move a horizontal break by extending one adjacent run, keeping the
    // other one nonempty. Reject extrapolations that cross another edge
    // or remove an open center.
    static void breaks(Bytes& data, const Bytes& plane, const Bytes& centers,
                       const std::vector<Feature>& samples, int w, int h, int limit, int deck)
    {
        Bytes top(w),bottom(w);
        for (int p = 4; p < int(data.size()); p += 4+data[p+3]) {
            int q = p+4+data[p+3];
            if (q == int(data.size())) break;
            int y = data[q]+256*data[q+1];
            int a = data[p+2], b = data[q+2];
            int best = 0, shift = 0;
            if (data[p+3] == data[q+3]) continue;
            bool onDeck = deck >= 0 && std::abs(deck-y) <= limit && data[p+3] == 16 && data[q+3] == 8;
            for (int sign : {-1,1}) {
                int total = 0;
                for (int n = 1; n <= limit; ++n) {
                    int d = n*sign;
                    if (a+d <= 0 || a+d > 255 || b-d <= 0 || b-d > 255) break;
                    int j = sign > 0 ? d-1 : d;
                    if (!scan(data,p,a+j,top) || !scan(data,q,j,bottom)) break;
                    if (!sameBreak(data,p,q,d)) break;
                    int edge = 0;
                    bool valid = true;
                    for (int x = 0; x < w; ++x) {
                        int side = int(top[x])-int(bottom[x]);
                        if (!side) continue;
                        int k = (y+j)*w+x;
                        int gain = coverage(plane,centers,x,y+j,w,h);
                        if (centers[k] && sign*side < 0) valid = false;
                        total += sign*side*gain-1;
                        edge += contrast(samples,w,h,x,y+d-2*side,true)
                                - contrast(samples,w,h,x,y-2*side,true);
                    }
                    if (!valid) break;
                    if (onDeck ? std::abs(y+d-deck) < std::abs(y+shift-deck) : total+edge > best) {
                        best = total+edge;
                        shift = d;
                    }
                }
            }
            if (!shift) continue;
            data[p+2] += shift;
            data[q] = (y+shift)&255;
            data[q+1] = (y+shift)>>8;
            data[q+2] -= shift;
            for (int e = q+4; e < q+4+data[q+3]; e += 4) {
                unsigned packed = word(data,e);
                int step = int((packed+4096)&8191)-4096;
                packed += (step*shift)*8192;
                store(data,e,packed);
            }
        }
    }

    // Keep an interior pixel of every original overlap in both rows.
    // Where two spans did not touch, neither can move past the midpoint
    // of that gap. This also protects diagonal, one-pixel-wide strips.
    static void constrain(int a, int b, int side, const Edges& neighbors, int& l, int& r)
    {
        for (size_t i = 0; i < neighbors.size(); i += 2) {
            int x = neighbors[i], y = neighbors[i+1];
            if (side < 0 && y <= a) l = std::max(l,(y+a)/2);
            if (side > 0 && x >= b) r = std::min(r,(x+b)/2);
            int start = std::max(x,a), end = std::min(y,b);
            if (start >= end) continue;
            if (side < 0) r = std::min(r,(start+end-1)/2);
            else l = std::max(l,(start+end+1)/2);
        }
    }

    static Rows decode(const Bytes& data, int h)
    {
        Rows rows(h);
        for (int p = 4; p < int(data.size()); p += 4+data[p+3]) {
            int y = data[p]+256*data[p+1];
            for (int j = 0; j < data[p+2]; ++j)
                for (int i = p+4; i < p+4+data[p+3]; i += 4)
                    rows[y+j].push_back(crossing(word(data,i),j));
        }
        return rows;
    }

    // Scores accumulate along a line. The prefix sum measures gained or
    // lost floor to one side of the edge. Search only endpoints within
    // the original fit tolerance plus three pixels for the art transition.
    static void refine(Bytes& data, const Bytes& plane, const Bytes& centers, const Bytes& image, const Bytes& bg,
                       int w, int h, int tolerance, int map)
    {
        auto samples = features(image,bg,w);
        const auto original = data;
        const auto rows = decode(data,h);
        auto seams = rows;
        const int limit = tolerance + 3;
        const int stride = 2*limit + 1;
        constexpr int forbidden = -1000000;
        std::vector<int> score(255*stride);
        for (int p = 4; p < int(data.size()); p += 4+data[p+3]) {
            int y = data[p]+data[p+1]*256;
            int count = data[p+2], end = p+4+data[p+3];
            for (int e = p+4; e < end; e += 4) {
                auto edge = word(original,e);
                int side = (e-p-4)%8 ? 1 : -1;
                for (int j = 0; j < count; ++j) {
                    int x = crossing(edge,j);
                    int l = e == p+4 ? 0 : (crossing(word(original,e-4),j)+x)/2+1;
                    int r = e+4 == end ? w : (crossing(word(original,e+4),j)+x)/2;
                    auto* row = score.data() + stride*j + limit;
                    // Count a lost walkable pixel more heavily than a
                    // small expansion. Align the visible edge two pixels
                    // inside the fitted floor.
                    int a = side < 0 ? x : crossing(word(original,e-4),j);
                    int b = side < 0 ? crossing(word(original,e+4),j) : x;
                    if (y+j > 0) constrain(a,b,side,rows[y+j-1],l,r);
                    if (y+j+1 < h) constrain(a,b,side,rows[y+j+1],l,r);
                    if (x == 0 || x == w) l = r = x;
                    for (int u = std::max(l,x-limit); u < std::min(r,x+limit); ++u) {
                        if (!centers[(y+j)*w+u]) continue;
                        if (side == 1 && u < x) l = u+1;
                        if (side == -1 && u >= x) r = std::min(r,u);
                    }
                    int neighbor = -1;
                    int rowIndex = j == 0 ? y-1 : j+1 == count ? y+count : -1;
                    if (rowIndex >= 0 && rowIndex < h) {
                        // Keep neighboring runs smooth where the same edge continues.
                        const auto& other = seams[rowIndex];
                        for (size_t t = side > 0; t < other.size(); t += 2)
                            if (std::abs(other[t]-x) <= 6) neighbor = other[t];
                    }
                    int sum = 0;
                    for (int k = -limit; k <= limit; ++k) {
                        int u = x+k;
                        row[k] = u < l || u > r ? forbidden :
                            side*sum - std::abs(k) + contrast(samples,w,h,u-2*side,y+j);
                        if (neighbor >= 0)
                            row[k] -= 24*std::max(0,std::abs(u-neighbor)-4);
                        if (u >= 0 && u < w) sum += coverage(plane,centers,u,y+j,w,h);
                    }
                }
                auto value = [&](unsigned packed) {
                    int sum = 0;
                    for (int j = 0; j < count; ++j) {
                        int offset = crossing(packed,j) - crossing(edge,j);
                        if (std::abs(offset) > limit) return forbidden;
                        int points = score[j*stride+limit+offset];
                        if (points <= forbidden) return forbidden;
                        sum += points;
                    }
                    return sum;
                };
                int best = value(edge);
                unsigned chosen = edge;
                int slope = int((edge+4096)&8191)-4096;
                for (int a = -limit; a <= limit; ++a) {
                    int base = int(edge>>13) + a*256;
                    if (base < 0 || base >= (1<<19)) continue;
                    for (int b = -limit; b <= limit; ++b) {
                        int step = count == 1 ? 0 : slope + (b-a)*256/(count-1);
                        if (step < -4096 || step > 4095) continue;
                        unsigned candidate = (unsigned(base)<<13) | (step&8191);
                        int result = value(candidate);
                        if (result > best) {
                            best = result;
                            chosen = candidate;
                        }
                    }
                }
                store(data,e,chosen);
                seams[y+count-1][(e-p-4)/4] = crossing(chosen,count-1);
            }
        }
        int deck = map == 12 && w >= 836 && h >= 210 ? deckTop(samples,w) : -1;
        breaks(data,plane,centers,samples,w,h,std::min(8,tolerance),deck);
    }
}
