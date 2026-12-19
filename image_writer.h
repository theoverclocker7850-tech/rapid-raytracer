#ifndef IMAGE_WRITER_H
#define IMAGE_WRITER_H

#include "color.h"

#include <array>
#include <cstdint>
#include <limits>
#include <ostream>
#include <stdexcept>
#include <string>
#ifdef BARE_METAL_LINUX
#include <vector>
#else
#include <zlib.h>
#endif

class ppm_writer {
  public:
    static constexpr int bytes_per_pixel = 12;  // Three decimal bytes plus separators.

    ppm_writer(std::ostream& out, int width, int height) : out(out) {
        out << "P3\n" << width << ' ' << height << "\n255\n";
    }

    static void append(std::string& batch, int, const rgb8& pixel) {
        char buffer[bytes_per_pixel];
        char* pos = buffer;
        for (int channel = 0; channel < 3; ++channel) {
            const auto value = pixel[channel];
            if (value >= 100) *pos++ = '0' + value / 100;
            if (value >= 10)  *pos++ = '0' + value / 10 % 10;
            *pos++ = '0' + value % 10;
            *pos++ = channel == 2 ? '\n' : ' ';
        }
        batch.append(buffer, pos);
    }

    void write(std::string batch) { out << batch; }
    void finish() { out.flush(); }

  private:
    std::ostream& out;
};

// Both encoders split one zlib stream across consecutive PNG IDAT chunks.
class png_writer {
  public:
    static constexpr int bytes_per_pixel = 3;

    png_writer(std::ostream& out, int width, int height) : out(out) {
        out.write("\x89PNG\r\n\x1a\n", 8);
        unsigned char header[13] = {};
        store_u32(header, width);
        store_u32(header + 4, height);
        header[8] = 8;  // Bits per channel.
        header[9] = 2;  // Truecolor RGB.
        chunk("IHDR", header, sizeof header);
        start_stream();
    }

    png_writer(const png_writer&) = delete;
    png_writer& operator=(const png_writer&) = delete;

    static void append(std::string& batch, int x, const rgb8& pixel) {
        if (x == 0)
            batch.push_back(0);  // One filter byte per row, even when batches split rows.
        batch.append(reinterpret_cast<const char*>(pixel.data()), pixel.size());
    }

    void finish() {
        finish_stream();
        chunk("IEND", nullptr, 0);
        out.flush();
    }

  private:
    std::ostream& out;

    // PNG lengths, dimensions and checksums use network byte order on every CPU.
    static void store_u32(unsigned char* dest, std::uint32_t value) {
        for (int i = 0; i < 4; ++i)
            dest[i] = static_cast<unsigned char>(value >> (24 - 8*i));
    }

    void chunk(const char* type, const unsigned char* data, std::uint32_t length) {
        unsigned char word[4];
        store_u32(word, length);
        out.write(reinterpret_cast<const char*>(word), 4);
        out.write(type, 4);
        // The CRC covers the chunk type and payload only.
        auto crc = crc32(0, reinterpret_cast<const unsigned char*>(type), 4);
        if (length) {
            out.write(reinterpret_cast<const char*>(data), length);
            crc = crc32(crc, data, length);
        }
        store_u32(word, static_cast<std::uint32_t>(crc));
        out.write(reinterpret_cast<const char*>(word), 4);
    }

#ifdef BARE_METAL_LINUX
    // A stored DEFLATE block holds up to 65535 bytes after its five-byte header.
    std::vector<unsigned char> block = std::vector<unsigned char>(5 + 65535);
    std::uint32_t used = 0;
    std::uint32_t adler_a = 1, adler_b = 0;

    static std::uint32_t crc32(std::uint32_t crc, const unsigned char* data, std::uint32_t size) {
        static const auto table = []() -> std::array<std::uint32_t, 256> {
            std::array<std::uint32_t, 256> entries;
            for (unsigned i = 0; i < entries.size(); ++i) {
                std::uint32_t c = i;
                for (int bit = 0; bit < 8; ++bit)
                    c = (c >> 1) ^ ((c & 1) ? 0xedb88320u : 0);
                entries[i] = c;
            }
            return entries;
        }();
        crc = ~crc;
        for (std::uint32_t i = 0; i < size; ++i)
            crc = table[(crc ^ data[i]) & 255] ^ (crc >> 8);
        return ~crc;
    }

    void start_stream() {
        const unsigned char header[] = {0x78, 0x01};  // zlib stream with stored blocks.
        chunk("IDAT", header, sizeof header);
    }

    void write_block(bool last) {
        // DEFLATE uses little-endian lengths followed by their one's complement.
        block[0] = last ? 1 : 0;
        block[1] = used & 255;
        block[2] = used >> 8;
        block[3] = ~used & 255;
        block[4] = (~used >> 8) & 255;
        chunk("IDAT", block.data(), 5 + used);
        used = 0;
    }

    void finish_stream() {
        write_block(true);
        unsigned char checksum[4];
        store_u32(checksum, (adler_b << 16) | adler_a);
        chunk("IDAT", checksum, sizeof checksum);
    }

  public:
    void write(std::string batch) {
        // Treat each byte as unsigned, regardless of the target's plain char type.
        for (unsigned char value : batch) {
            if (used == 65535)
                write_block(false);
            block[5 + used++] = value;
            adler_a = (adler_a + value) % 65521;
            adler_b = (adler_b + adler_a) % 65521;
        }
    }
#else
    z_stream stream{};
    unsigned char buffer[65536];

    void start_stream() {
        if (deflateInit(&stream, Z_BEST_SPEED) != Z_OK)
            throw std::runtime_error("Cannot initialize PNG compression");
        stream.next_out = buffer;
        stream.avail_out = sizeof buffer;
    }

    void finish_stream() {
        stream.next_in = nullptr;
        while (compress_block(Z_FINISH) != Z_STREAM_END) {}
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

  public:
    ~png_writer() { deflateEnd(&stream); }

    void write(std::string batch) {
        if (batch.size() > std::numeric_limits<uInt>::max())
            throw std::length_error("PNG batch too large");
        stream.next_in = reinterpret_cast<Bytef*>(batch.data());
        stream.avail_in = static_cast<uInt>(batch.size());
        while (stream.avail_in)
            compress_block(Z_NO_FLUSH);
    }
#endif
};

#endif
