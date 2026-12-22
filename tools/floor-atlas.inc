// Render the static walking plane in full-background coordinates. Holes
// in collision often mark items, characters or furniture. Keep exterior
// walls, then restore real voids using the artwork, without MAP sprites.
static void fillIslands(Bytes& pixels, int width, int limit)
{
    std::vector<int> queue;
    for (int i = 0; i < int(pixels.size()); ++i) {
        if (pixels[i]) continue;
        pixels[i] = 2;
        queue.assign(1,i);
        bool border = false;
        for (size_t j = 0; j < queue.size(); ++j) {
            int p = queue[j];
            for (int q : {p-1,p+1,p-width,p+width}) {
                if (q < 0 || q >= int(pixels.size()) || std::abs(q%width-p%width) > 1)
                    border = true;
                else if (!pixels[q]) {
                    pixels[q] = 2;
                    queue.push_back(q);
                }
            }
        }
        if (!border && int(queue.size()) < limit)
            for (int p : queue) pixels[p] = 1;
    }
    for (auto& pixel : pixels) if (pixel == 2) pixel = 0;
}

static unsigned word(const Bytes& data, int i)
{
    return data.at(i) | data.at(i+1)<<8 | data.at(i+2)<<16 | unsigned(data.at(i+3))<<24;
}

// The MAP tile list determines the TFS layout. Missing tiles consume
// no pixels. Check every time-of-day CLUT before calling a pixel black.
static Bytes artwork(const Bytes& map, const Bytes& bg, int w, int h, Bytes& image)
{
    Bytes lit(256);
    for (int i = 0; i < int(bg[4]); ++i) {
        for (int j = 0; j < 256; ++j) {
            int p = 8 + i*512 + j*2;
            int c = bg[p] + bg[p+1]*256;
            lit[j] |= (c & 0x7fff) != 0;
        }
    }
    Bytes pixels(w*h);
    image.resize(w*h);
    int tile = word(map,0) + 152;
    int pos = 8 + 512*bg[4];
    for (int y = 0; y < h; y += 128) {
        for (int x = 0; x < w; x += 128, tile += 4) {
            if (word(map,tile) == 0xffffffffu) continue;
            pos += 4;
            for (int j = 0; j < 128; ++j)
                for (int k = 0; k < 128; ++k) {
                    int p = (y+j)*w+x+k;
                    image[p] = bg.at(pos++);
                    pixels[p] = lit[image[p]];
                }
        }
    }
    if (pos != int(bg.size())) return {};
    // Some foreground pieces cover black holes in otherwise walkable
    // ground. The holes carry no information about the receiving surface.
    // Trust actual walkable cells there, without treating the sprite's
    // rectangle as a new platform.
    int setup = word(map,0);
    if (setup > 12) {
        auto half = [&](int p) { return int16_t(map.at(p)+256*map.at(p+1)); };
        int table = word(map,setup-12);
        int count = half(table);
        int objects = table + 2 + count*18;
        for (int i = 0; i < half(objects); ++i) {
            int object = objects + 2 + 38*i;
            if (half(object+36) & 128) continue;
            int x = half(object+32), y = half(object+34);
            for (int k = 0; k < 8; ++k) {
                int frame = half(object+2*k);
                if (frame < 0 || frame >= count) continue;
                int sprite = table + 2 + frame*18;
                int right = std::min(w,x+half(sprite+4));
                int bottom = std::min(h,y+half(sprite+6));
                for (int j = std::max(y,0); j < bottom; ++j)
                    for (int l = std::max(x,0); l < right; ++l)
                        if (!pixels[j*w+l]) pixels[j*w+l] = 3;
            }
        }
    }
    fillIslands(pixels,w,384);
    return pixels;
}

// Invert the fixed field camera at the center of each background pixel.
// The stored eye and target coordinates are half world units. Cell (50,50)
// starts at the origin and rows advance toward negative Z.
static Bytes projectPlane(const Bytes& map, int w, int h, Bytes& centers)
{
    int setup = word(map,0);
    auto camera = [&](int i) { return 2.0 * int(word(map,setup+i*4)); };
    double eyeX = camera(0), eyeY = camera(1), eyeZ = camera(2);
    double x = camera(3)-eyeX, y = camera(4)-eyeY, z = camera(5)-eyeZ;
    double horizontal = std::sqrt(x*x+z*z);
    double length = std::sqrt(horizontal*horizontal+y*y);
    if (!horizontal || !length) return {};
    double distance = word(map,setup+108);
    double sinYaw = x / horizontal, cosYaw = z / horizontal;
    double sinPitch = y / length, cosPitch = horizontal / length;
    Bytes grid(map.end()-10000,map.end());
    for (auto& cell : grid) cell = !(cell & 128);
    auto open = grid;
    fillIslands(grid,100,10000);
    for (int i = 0; i < 10000; ++i)
        if (grid[i] && !open[i]) grid[i] = 2;

    int entities = word(map,setup-8);
    int floorY = int16_t(word(map,entities+20)); // first warp shares the walkable plane
    // Pin open cell centers to the same plane when refining the projected
    // contour. A painted texture boundary cannot clip across these points.
    centers.resize(w*h);
    for (int i = 0; i < 10000; ++i) {
        if (map[map.size()-10000+i] & 128) continue;
        double u = (i%100)*100 - 4950 - eyeX;
        double v = floorY - eyeY;
        double d = 4950 - (i/100)*100 - eyeZ;
        double forward = u*sinYaw + d*cosYaw;
        double depth = forward*cosPitch + v*sinPitch;
        if (depth <= 1) continue;
        double tx = w/2 + distance*(u*cosYaw - d*sinYaw)/depth;
        double ty = h/2 + distance*(v*cosPitch - forward*sinPitch)/depth;
        if (tx >= 0 && tx < w && ty >= 0 && ty < h) centers[int(ty)*w+int(tx)] = 1;
    }
    Bytes pixels(w*h);
    for (int j = 0; j < h; ++j) {
        double v = j + .5 - h/2;
        double down = distance*sinPitch + v*cosPitch;
        if (down <= 0) continue;
        double scale = (floorY-eyeY) / down;
        double forward = distance*cosPitch - v*sinPitch;
        for (int i = 0; i < w; ++i) {
            double u = i + .5 - w/2;
            double tx = 50 + (eyeX + scale*(u*cosYaw + forward*sinYaw))/100;
            double tz = 50 - (eyeZ + scale*(forward*cosYaw - u*sinYaw))/100;
            if (tx >= 0 && tx < 100 && tz >= 0 && tz < 100)
                pixels[j*w+i] = grid[int(tz)*100+int(tx)];
        }
    }
    return pixels;
}

using Edges = std::vector<int>;
using Rows = std::vector<Edges>;

// A small box filter rounds tile stair steps. Start with a two-pixel
// extension. On tight sectors a wider filter smooths the projected grid
// and slightly favours retaining the edge of the walkable floor.
static Rows outline(const Bytes& pixels, int w, int h, int radius)
{
    std::vector<int> sum((w+1)*(h+1));
    for (int y = 0; y < h; ++y) {
        int count = 0;
        for (int x = 0; x < w; ++x) {
            count += pixels[y*w+x];
            sum[(y+1)*(w+1)+x+1] = sum[y*(w+1)+x+1] + count;
        }
    }
    Rows rows(h);
    for (int y = 0; y < h; ++y) {
        bool covered = false;
        int t = std::max(y-radius,0), b = std::min(y+radius+1,h);
        for (int x = 0; x <= w; ++x) {
            int l = std::max(x-radius,0), r = std::min(x+radius+1,w);
            int area = sum[b*(w+1)+r] - sum[b*(w+1)+l] - sum[t*(w+1)+r] + sum[t*(w+1)+l];
            bool floor = x < w && (radius <= 2 ? area > 0 : 2*area >= (b-t)*(r-l-4-radius/5));
            if (floor != covered) rows[y].push_back(x);
            covered = floor;
        }
    }
    return rows;
}
