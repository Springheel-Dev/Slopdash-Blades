// Writes a short Motion-JPEG AVI of moving test frames with core/mjpeg.cpp, on
// the PC, for tools to check (each frame decoded by an independent decoder).
//
//   g++ -O2 -I src -o build/pc/test_mjpeg.exe tests/test_mjpeg.cpp src/core/mjpeg.cpp
//   build/pc/test_mjpeg.exe <out.avi> [width height frames]
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#include "core/mjpeg.h"

int main(int argc, char** argv)
{
    if (argc < 2)
        return 2;
    int w = argc > 4 ? atoi(argv[2]) : 640, h = argc > 4 ? atoi(argv[3]) : 360, n = argc > 4 ? atoi(argv[4]) : 60;
    FILE* f = fopen(argv[1], "wb");
    if (!f)
        return 1;
    mjpeg::AviWriter avi(w, h, 30);
    std::vector<unsigned char> head = avi.Header();
    fwrite(&head[0], 1, head.size(), f);
    std::vector<unsigned char> rgb(w * h * 3);
    for (int i = 0; i < n; i++)
    {
        // A gradient, a moving white square and colour bars: edges, flat areas, colour.
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
            {
                unsigned char* p = &rgb[(y * w + x) * 3];
                p[0] = (unsigned char)(x * 255 / w);
                p[1] = (unsigned char)(y * 255 / h);
                p[2] = (unsigned char)((x / 80) % 2 ? 200 : 40);
                int sx = (i * 8) % (w - 64);
                if (x >= sx && x < sx + 64 && y >= h / 3 && y < h / 3 + 64)
                    p[0] = p[1] = p[2] = 255;
            }
        std::vector<unsigned char> jpeg;
        mjpeg::Encode(&rgb[0], w, h, w * 3, 75, jpeg);
        // The recorder's way (a fixed buffer, nothing allocated): the same bytes,
        // and 0 when the buffer's too small.
        std::vector<unsigned char> fixed(jpeg.size() + 16);
        if (mjpeg::Encode(&rgb[0], w, h, w * 3, 75, &fixed[0], fixed.size()) != jpeg.size() ||
            memcmp(&fixed[0], &jpeg[0], jpeg.size()) ||
            mjpeg::Encode(&rgb[0], w, h, w * 3, 75, &fixed[0], jpeg.size() - 1) != 0)
        {
            printf("frame %d: the fixed-buffer encoding differs\n", i);
            return 1;
        }
        std::vector<unsigned char> chunk = avi.Frame(jpeg);
        fwrite(&chunk[0], 1, chunk.size(), f);
        if (i == 0)
        {
            FILE* j = fopen((std::string(argv[1]) + ".frame0.jpg").c_str(), "wb");
            fwrite(&jpeg[0], 1, jpeg.size(), j);
            fclose(j);
            FILE* r = fopen((std::string(argv[1]) + ".frame0.rgb").c_str(), "wb");
            fwrite(&rgb[0], 1, rgb.size(), r);
            fclose(r);
        }
    }
    std::vector<unsigned char> index = avi.Index();
    fwrite(&index[0], 1, index.size(), f);
    head = avi.Header();
    unsigned char fixedHead[mjpeg::AviWriter::kHeaderSize];
    if (avi.Header(fixedHead) != head.size() || memcmp(fixedHead, &head[0], head.size()))
    {
        printf("the fixed-buffer header differs\n");
        return 1;
    }
    fseek(f, 0, SEEK_SET);
    fwrite(&head[0], 1, head.size(), f);
    fclose(f);
    printf("%d frames, %dx%d, movie %u bytes\n", (int)avi.Frames(), w, h, (unsigned)avi.MovieBytes());
    return 0;
}
