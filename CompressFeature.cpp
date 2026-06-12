#include "HuffmanInternal.h"

#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>

namespace huffman {

void compressFile(const std::filesystem::path& inputPath, const std::filesystem::path& outputPath) {
    const auto data = readFileBytes(inputPath);
    if (data.empty()) {
        throw std::runtime_error("输入文件为空，无法压缩");
    }

    const auto frequencies = countFrequencies(data);
    auto context = buildTree(frequencies);
    makeCodes(context);

    std::ofstream output(outputPath, std::ios::binary);
    if (!output) {
        throw std::runtime_error("无法创建文件：" + pathToUtf8(outputPath));
    }

    output.write(kMagic, sizeof(kMagic));
    writeUInt64(output, data.size());

    const std::uint16_t uniqueCount = countUniqueChars(frequencies);
    writeUInt16(output, uniqueCount);

    for (int i = 0; i < 256; ++i) {
        if (frequencies[i] > 0) {
            const auto ch = static_cast<Byte>(i);
            output.write(reinterpret_cast<const char*>(&ch), 1);
            writeUInt64(output, frequencies[i]);
        }
    }

    if (uniqueCount != 1) {
        writeCompressedData(output, data, context.codes);
    }

    const std::uint32_t crc32 = calculateCrc32(data);
    writeUInt32(output, crc32);
    output.close();

    const auto originalSize = std::filesystem::file_size(inputPath);
    const auto compressedSize = std::filesystem::file_size(outputPath);
    const double ratio = 1.0 - static_cast<double>(compressedSize) / static_cast<double>(originalSize);

    printSourceSummary(data, frequencies);
    std::cout << "\n压缩完成\n"
              << "压缩文件路径：" << pathToUtf8(outputPath) << '\n'
              << "原文件字节数：" << originalSize << '\n'
              << "压缩文件字节数：" << compressedSize << '\n'
              << "CRC32：0x" << std::hex << std::uppercase << std::setw(8) << std::setfill('0') << crc32
              << std::dec << std::nouppercase << std::setfill(' ') << '\n'
              << "带权路径长度 WPL：" << calculateWpl(frequencies, context.codes) << " 位\n"
              << "压缩率：" << std::fixed << std::setprecision(2) << ratio * 100 << "%\n";
}

} // namespace huffman
