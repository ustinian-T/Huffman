#include "HuffmanInternal.h"

#include <array>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace huffman {

void decompressFile(const std::filesystem::path& inputPath, const std::filesystem::path& outputPath) {
    std::ifstream input(inputPath, std::ios::binary);
    if (!input) {
        throw std::runtime_error("无法打开文件：" + pathToUtf8(inputPath));
    }

    char magic[sizeof(kMagic)]{};
    ensureRead(input, magic, sizeof(magic), "压缩文件头不完整");
    if (std::strncmp(magic, kMagic, sizeof(kMagic)) != 0) {
        throw std::runtime_error("不是有效的新版哈夫曼压缩文件，请使用 HFM2 格式文件");
    }

    const std::uint64_t totalBytes = readUInt64(input);
    const std::uint16_t uniqueCount = readUInt16(input);

    std::array<UInt64, 256> frequencies{};
    for (std::uint16_t i = 0; i < uniqueCount; ++i) {
        Byte ch{};
        ensureRead(input, reinterpret_cast<char*>(&ch), 1, "频率表不完整");
        frequencies[ch] = readUInt64(input);
    }

    auto context = buildTree(frequencies);

    std::ofstream output(outputPath, std::ios::binary);
    if (!output) {
        throw std::runtime_error("无法创建文件：" + pathToUtf8(outputPath));
    }

    std::uint64_t written = 0;
    std::uint32_t crc = kCrc32Initial;

    if (uniqueCount == 1) {
        Byte onlyChar = 0;
        for (int i = 0; i < 256; ++i) {
            if (frequencies[i] > 0) {
                onlyChar = static_cast<Byte>(i);
            }
        }

        for (std::uint64_t i = 0; i < totalBytes; ++i) {
            writeDecodedByte(output, onlyChar, written, crc);
        }

        output.close();
        verifyCrc32(input, ~crc);
        std::cout << "\n解压完成\n"
                  << "还原字节数：" << totalBytes << '\n'
                  << "输出文件：" << pathToUtf8(outputPath) << '\n'
                  << "CRC32 校验：通过\n";
        return;
    }

    if (context.root == nullptr) {
        throw std::runtime_error("压缩文件频率表无效");
    }

    Node* current = context.root;
    char raw{};

    while (written < totalBytes && input.read(&raw, 1)) {
        const auto value = static_cast<Byte>(raw);
        for (int bit = 7; bit >= 0 && written < totalBytes; --bit) {
            current = ((value >> bit) & 1u) ? current->right : current->left;
            if (current == nullptr) {
                throw std::runtime_error("压缩位流已损坏");
            }

            if (current->isLeaf()) {
                writeDecodedByte(output, current->ch, written, crc);
                current = context.root;
            }
        }
    }

    if (written != totalBytes) {
        throw std::runtime_error("压缩数据不完整");
    }

    output.close();
    verifyCrc32(input, ~crc);
    std::cout << "\n解压完成\n"
              << "还原字节数：" << written << '\n'
              << "输出文件：" << pathToUtf8(outputPath) << '\n'
              << "CRC32 校验：通过\n";
}

} // namespace huffman
