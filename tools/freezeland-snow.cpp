// Build-only test scenery. Use the existing indexed ice and all three
// time-of-day palettes. No extra PS1 textures or in-game upload work.
#include "../src/IceSurface.hpp"
#include <cmath>
#include <iterator>
#include <fstream>
#include <vector>

static bool stamp(const char* path, int map, int columns, int rows)
{
    std::ifstream in(path, std::ios::binary);
    std::vector<unsigned char> data((std::istreambuf_iterator<char>(in)), {});
    constexpr int tile = 4 + 128 * 128;
    constexpr int header = 8 + 512 * 3;
    if (data.size() != size_t(header + columns * rows * tile) || data[0] != columns || data[1] ||
        data[2] != rows || data[3] || data[4] != 3 || data[5] || data[6] || data[7]) return false;

    // Use the original icy blue ramp for the lip, with a thin shadow
    // beneath the snow. Break up the silhouette by a few pixels.
    const unsigned char igloo[] = {1, 3, 5, 6, 10, 26, 43, 79};
    const unsigned char coast[] = {254, 254, 106, 222, 46, 87, 58, 21};
    const auto* ramp = map == 133 ? igloo : coast;
    for (int y = 0; y < rows * 128; ++y) {
        for (int x = 0; x < columns * 128; ++x) {
            int offset = header + (y / 128 * columns + x / 128) * tile;
            if (data[offset] + 256 * data[offset + 1] != x / 128 * 64 ||
                data[offset + 2] + 256 * data[offset + 3] != y / 128 * 128) return false;
            auto& px = data[offset + 4 + y % 128 * 128 + x % 128];
            int d = IceSurface::snow(map, x, y);
            if (d > 10) continue;
            unsigned seed = x * 71879u + y * 53987u;
            seed = (seed ^ (seed >> 12)) * 2654435761u;
            double wave = 2.3 * std::sin(x * .17 + y * .08) + 1.6 * std::cos(y * .29 - x * .11);
            double edge = d + wave + (seed >> 24) / 155.0 - .8;
            int rgb = data[8 + px * 2] + 256 * data[9 + px * 2];
            if ((rgb & 31) < 16 || edge > 3) continue;
            bool lip = IceSurface::snow(map, x, y + 3) > d;
            int shade = edge > 1 ? (lip ? 7 : 5) : edge > -1 ? (lip ? 5 : 3) : edge > -4 ? 2 : 0;
            if (((seed >> 18) & 7) < 3 && shade < 7) ++shade;
            if (shade < 3 && (rgb & 31) < 23) ++shade;
            px = ramp[shade];
        }
    }
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(data.data()), data.size());
    out.close();
    return bool(out);
}

int main()
{
    return stamp("work/DIGIMON/MAP/MAP9/FRZL14.TFS", 133, 7, 4) &&
           stamp("work/DIGIMON/MAP/MAP10/FRZL16.TFS", 135, 5, 6) ? 0 : 1;
}
