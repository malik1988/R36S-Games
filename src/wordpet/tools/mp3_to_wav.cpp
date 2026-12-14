// Convert an MP3 word pronunciation to a small mono 16-bit WAV for embedding.
// Uses the public-domain minimp3 decoder (third_party/minimp3).
#define MINIMP3_IMPLEMENTATION
#include "minimp3.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>

namespace {

const int TARGET_RATE = 22050;

void writeU32(std::vector<unsigned char> &out, uint32_t value)
{
    out.push_back((unsigned char)(value & 0xff));
    out.push_back((unsigned char)((value >> 8) & 0xff));
    out.push_back((unsigned char)((value >> 16) & 0xff));
    out.push_back((unsigned char)((value >> 24) & 0xff));
}

void writeU16(std::vector<unsigned char> &out, uint16_t value)
{
    out.push_back((unsigned char)(value & 0xff));
    out.push_back((unsigned char)((value >> 8) & 0xff));
}

bool writeWav(const char *path, const std::vector<short> &samples, int rate)
{
    uint32_t dataSize = (uint32_t)(samples.size() * sizeof(short));
    std::vector<unsigned char> out;
    out.insert(out.end(), {'R', 'I', 'F', 'F'});
    writeU32(out, 36 + dataSize);
    out.insert(out.end(), {'W', 'A', 'V', 'E'});
    out.insert(out.end(), {'f', 'm', 't', ' '});
    writeU32(out, 16);
    writeU16(out, 1);
    writeU16(out, 1);
    writeU32(out, (uint32_t)rate);
    writeU32(out, (uint32_t)rate * 2);
    writeU16(out, 2);
    writeU16(out, 16);
    out.insert(out.end(), {'d', 'a', 't', 'a'});
    writeU32(out, dataSize);
    const unsigned char *raw = reinterpret_cast<const unsigned char *>(samples.data());
    out.insert(out.end(), raw, raw + dataSize);

    std::ofstream file(path, std::ios::binary);
    if (!file) return false;
    file.write(reinterpret_cast<const char *>(out.data()), (std::streamsize)out.size());
    return (bool)file;
}

} // namespace

int main(int argc, char **argv)
{
    if (argc < 3) {
        std::fprintf(stderr, "usage: mp3_to_wav input.mp3 output.wav [rate]\n");
        return 2;
    }
    int targetRate = argc > 3 ? std::atoi(argv[3]) : TARGET_RATE;
    if (targetRate < 8000 || targetRate > 48000) targetRate = TARGET_RATE;

    std::ifstream file(argv[1], std::ios::binary | std::ios::ate);
    if (!file) {
        std::fprintf(stderr, "cannot open %s\n", argv[1]);
        return 1;
    }
    std::streamoff length = file.tellg();
    if (length <= 0) return 1;
    file.seekg(0, std::ios::beg);
    std::vector<unsigned char> bytes((size_t)length);
    file.read(reinterpret_cast<char *>(bytes.data()), length);
    if (!file) return 1;

    size_t offset = 0;
    if (bytes.size() >= 10 && std::memcmp(bytes.data(), "ID3", 3) == 0) {
        uint32_t tagSize = ((uint32_t)(bytes[6] & 0x7f) << 21) |
                           ((uint32_t)(bytes[7] & 0x7f) << 14) |
                           ((uint32_t)(bytes[8] & 0x7f) << 7) |
                           (uint32_t)(bytes[9] & 0x7f);
        offset = 10 + tagSize;
    }

    mp3dec_t decoder;
    mp3dec_init(&decoder);
    std::vector<short> mono;
    int sourceRate = 0;
    int sourceChannels = 0;
    short pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];

    while (offset + 4 <= bytes.size()) {
        mp3dec_frame_info_t info;
        int samples = mp3dec_decode_frame(&decoder, bytes.data() + offset,
                                          (int)(bytes.size() - offset), pcm, &info);
        if (info.frame_bytes <= 0) break;
        offset += (size_t)info.frame_bytes;
        if (samples <= 0) continue;
        if (sourceRate == 0) {
            sourceRate = info.hz;
            sourceChannels = info.channels;
        }
        for (int i = 0; i < samples; ++i) {
            if (sourceChannels >= 2) {
                int mixed = ((int)pcm[i * 2] + (int)pcm[i * 2 + 1]) / 2;
                mono.push_back((short)mixed);
            } else {
                mono.push_back(pcm[i]);
            }
        }
    }

    if (mono.empty() || sourceRate <= 0) {
        std::fprintf(stderr, "no MP3 frames decoded in %s\n", argv[1]);
        return 1;
    }

    std::vector<short> output;
    if (sourceRate == targetRate) {
        output = mono;
    } else {
        size_t count = (size_t)((double)mono.size() * targetRate / sourceRate);
        output.resize(count);
        for (size_t i = 0; i < count; ++i) {
            double src = (double)i * sourceRate / targetRate;
            size_t i0 = (size_t)src;
            size_t i1 = std::min(i0 + 1, mono.size() - 1);
            double frac = src - (double)i0;
            output[i] = (short)(mono[i0] * (1.0 - frac) + mono[i1] * frac);
        }
    }

    if (!writeWav(argv[2], output, targetRate)) {
        std::fprintf(stderr, "cannot write %s\n", argv[2]);
        return 1;
    }
    std::printf("%s: %d Hz %d ch -> %d Hz mono, %.2f s\n",
                argv[1], sourceRate, sourceChannels, targetRate,
                (double)output.size() / targetRate);
    return 0;
}
