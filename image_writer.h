#ifndef IMAGE_WRITER_H
#define IMAGE_WRITER_H

#include "color.h"

#include <charconv>
#include <cstdint>
#include <limits>
#include <ostream>
#include <stdexcept>
#include <string>
#include <zlib.h>

class ppm_writer {
  public:
    static constexpr int bytes_per_pixel = 12;  // "255 255 255\n"

    ppm_writer(std::ostream& out, int width, int height) : out(out) {
        out << "P3\n" << width << ' ' << height << "\n255\n";
    }

    static void append(std::string& batch, int, const rgb8& pixel) {
        char buffer[bytes_per_pixel];
        char* pos = buffer;
        for (int channel = 0; channel < 3; ++channel) {
            pos = std::to_chars(pos, pos + 3, pixel[channel]).ptr;
            *pos++ = channel == 2 ? '\n' : ' ';
        }
        batch.append(buffer, pos);
    }

    void write(std::string batch) { out << batch; }
    void finish() { out.flush(); }

  private:
    std::ostream& out;
};

// Non-interlaced, 8-bit RGB. All IDAT chunks share one zlib stream.
class png_writer {
  public:
    static constexpr int bytes_per_pixel = 3;

    png_writer(std::ostream& out, int width, int height) : out(out) {
        out.write("\x89PNG\r\n\x1a\n", 8);
        unsigned char header[13] = {};
        store_u32(header, width);
        store_u32(header + 4, height);
        header[8] = 8;  // Bit depth
        header[9] = 2;  // RGB
        chunk("IHDR", header, sizeof header);
        if (deflateInit(&stream, Z_BEST_SPEED) != Z_OK)
            throw std::runtime_error("Cannot initialize PNG compression");
        stream.next_out = buffer;
        stream.avail_out = sizeof buffer;
    }

    png_writer(const png_writer&) = delete;
    png_writer& operator=(const png_writer&) = delete;
    ~png_writer() { deflateEnd(&stream); }

    static void append(std::string& batch, int x, const rgb8& pixel) {
        if (x == 0)
            batch.push_back(0);  // PNG filter type 0 at the start of each row.
        batch.append(reinterpret_cast<const char*>(pixel.data()), pixel.size());
    }

    void write(std::string batch) {
        if (batch.size() > std::numeric_limits<uInt>::max())
            throw std::length_error("PNG batch too large");
        stream.next_in = reinterpret_cast<Bytef*>(batch.data());
        stream.avail_in = static_cast<uInt>(batch.size());
        while (stream.avail_in)
            compress_block(Z_NO_FLUSH);
    }

    void finish() {
        stream.next_in = nullptr;
        while (compress_block(Z_FINISH) != Z_STREAM_END) {}
        chunk("IEND", nullptr, 0);
        out.flush();
    }

  private:
    std::ostream& out;
    z_stream stream{};
    unsigned char buffer[65536];

    static void store_u32(unsigned char* dest, std::uint32_t value) {
        for (int i = 0; i < 4; ++i)
            dest[i] = static_cast<unsigned char>(value >> (24 - 8*i));
    }

    void chunk(const char* type, const unsigned char* data, uInt length) {
        unsigned char word[4];
        store_u32(word, length);
        out.write(reinterpret_cast<const char*>(word), 4);
        out.write(type, 4);
        auto crc = crc32(0, reinterpret_cast<const Bytef*>(type), 4);
        if (length) {
            out.write(reinterpret_cast<const char*>(data), length);
            crc = crc32(crc, data, length);
        }
        store_u32(word, crc);
        out.write(reinterpret_cast<const char*>(word), 4);
    }

    int compress_block(int flush) {
        int result = deflate(&stream, flush);
        if (result != Z_OK && result != Z_STREAM_END)
            throw std::runtime_error("PNG compression failed");
        if (!stream.avail_out || result == Z_STREAM_END) {
            chunk("IDAT", buffer, sizeof buffer - stream.avail_out);
            stream.next_out = buffer;
            stream.avail_out = sizeof buffer;
        }
        return result;
    }
};

#endif
