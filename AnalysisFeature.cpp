#include "HuffmanCodec.h"
#include "HuffmanInternal.h"

#include <iostream>
#include <stdexcept>

namespace huffman {

void printAnalysisReport(const std::filesystem::path& inputPath) {
    const auto data = readFileBytes(inputPath);
    if (data.empty()) {
        throw std::runtime_error("输入文件为空，无法统计");
    }

    const auto frequencies = countFrequencies(data);
    auto context = buildTree(frequencies);
    makeCodes(context);

    printSourceSummary(data, frequencies);
    printFrequencyCodeTable(data, frequencies, context.codes);

    const UInt64 wpl = calculateWpl(frequencies, context.codes);
    std::cout << "\n编码统计\n"
              << "哈夫曼编码总位数（WPL）：" << wpl << " 位\n"
              << "理论编码字节数（不含文件头）：" << ((wpl + 7) / 8) << " 字节\n";

    printHuffmanTree(context.root, context.codes);
}

void printCodeTable(const std::filesystem::path& inputPath) {
    printAnalysisReport(inputPath);
}

} // namespace huffman
