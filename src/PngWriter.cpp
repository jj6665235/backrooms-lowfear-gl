#include "PngWriter.h"

#include <cstdio>
#include <cstring>

namespace {

uint32_t crcTable[256];
bool crcReady = false;

void initCRC() {
    for (uint32_t n = 0; n < 256; ++n) {
        uint32_t c = n;
        for (int k = 0; k < 8; ++k) c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
        crcTable[n] = c;
    }
    crcReady = true;
}

uint32_t crc32(const unsigned char* buf, size_t len, uint32_t crc = 0xFFFFFFFFu) {
    if (!crcReady) initCRC();
    for (size_t i = 0; i < len; ++i) crc = crcTable[(crc ^ buf[i]) & 0xFF] ^ (crc >> 8);
    return crc;
}

uint32_t adler32(const unsigned char* data, size_t len) {
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < len; ++i) {
        a = (a + data[i]) % 65521;
        b = (b + a) % 65521;
    }
    return (b << 16) | a;
}

void put32(std::vector<unsigned char>& v, uint32_t x) {
    v.push_back((x >> 24) & 0xFF);
    v.push_back((x >> 16) & 0xFF);
    v.push_back((x >> 8) & 0xFF);
    v.push_back(x & 0xFF);
}

void writeChunk(std::vector<unsigned char>& out, const char type[4],
                const std::vector<unsigned char>& data) {
    put32(out, (uint32_t)data.size());
    size_t crcStart = out.size();
    for (int i = 0; i < 4; ++i) out.push_back((unsigned char)type[i]);
    out.insert(out.end(), data.begin(), data.end());
    uint32_t c = crc32(out.data() + crcStart, out.size() - crcStart) ^ 0xFFFFFFFFu;
    put32(out, c);
}

// zlib stream made of uncompressed ("stored") deflate blocks.
void zlibStored(const std::vector<unsigned char>& raw, std::vector<unsigned char>& out) {
    out.push_back(0x78);
    out.push_back(0x01);
    size_t pos = 0;
    if (raw.empty()) {
        out.push_back(0x01);
        out.push_back(0x00); out.push_back(0x00);
        out.push_back(0xFF); out.push_back(0xFF);
    }
    while (pos < raw.size()) {
        size_t n = raw.size() - pos;
        if (n > 65535) n = 65535;
        bool last = (pos + n >= raw.size());
        out.push_back(last ? 0x01 : 0x00);
        out.push_back((unsigned char)(n & 0xFF));
        out.push_back((unsigned char)((n >> 8) & 0xFF));
        out.push_back((unsigned char)(~n & 0xFF));
        out.push_back((unsigned char)((~n >> 8) & 0xFF));
        out.insert(out.end(), raw.begin() + pos, raw.begin() + pos + n);
        pos += n;
    }
    put32(out, adler32(raw.data(), raw.size()));
}

}  // namespace

std::vector<unsigned char> encodePNG(int width, int height, int channels,
                                     const unsigned char* pixelsBottomUp) {
    std::vector<unsigned char> raw;
    raw.reserve((size_t)width * height * channels + height);
    for (int y = height - 1; y >= 0; --y) {  // PNG rows are top-down
        raw.push_back(0);                      // filter type: none
        raw.insert(raw.end(), pixelsBottomUp + (size_t)y * width * channels,
                   pixelsBottomUp + (size_t)(y + 1) * width * channels);
    }

    std::vector<unsigned char> z;
    zlibStored(raw, z);

    std::vector<unsigned char> png;
    const unsigned char sig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    png.insert(png.end(), sig, sig + 8);

    std::vector<unsigned char> ihdr;
    put32(ihdr, (uint32_t)width);
    put32(ihdr, (uint32_t)height);
    ihdr.push_back(8);                                        // bit depth
    ihdr.push_back((channels == 4) ? 6 : 2);                  // colour type
    ihdr.push_back(0);                                        // compression
    ihdr.push_back(0);                                        // filter
    ihdr.push_back(0);                                        // interlace
    writeChunk(png, "IHDR", ihdr);
    writeChunk(png, "IDAT", z);
    writeChunk(png, "IEND", std::vector<unsigned char>());
    return png;
}

bool writePNG(const std::string& path, int width, int height, int channels,
              const unsigned char* pixelsBottomUp) {
    std::vector<unsigned char> png = encodePNG(width, height, channels, pixelsBottomUp);
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) {
        printf("ERROR: cannot open %s for writing\n", path.c_str());
        return false;
    }
    size_t written = fwrite(png.data(), 1, png.size(), f);
    fclose(f);
    return written == png.size();
}
