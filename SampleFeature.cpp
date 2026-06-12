#include "HuffmanCodec.h"
#include "HuffmanInternal.h"

#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace huffman {

bool filesEqual(const std::filesystem::path& first, const std::filesystem::path& second) {
    return readFileBytes(first) == readFileBytes(second);
}

void runSampleTests(const std::filesystem::path& sampleDirectory) {
    namespace fs = std::filesystem;

    int count = 0;
    const std::vector<std::size_t> widths = {30, 10, 10, 10};
    const std::vector<Align> aligns = {Align::Left, Align::Right, Align::Right, Align::Left};

    std::cout << "\n样例自动测试\n";
    printTableBorder(widths);
    printTableRow({"测试文件", "原大小", "压缩后", "校验结果"}, widths, aligns);
    printTableBorder(widths);

    for (const auto& entry : fs::directory_iterator(sampleDirectory)) {
        const auto inputPath = entry.path();
        const bool shouldSkip = !entry.is_regular_file()
            || inputPath.extension() != ".txt"
            || pathToUtf8(inputPath.stem()).find("_restored") != std::string::npos;

        if (shouldSkip) {
            continue;
        }

        auto compressedPath = inputPath;
        compressedPath.replace_extension(".hfm");
        auto restoredName = inputPath.stem();
        restoredName += "_restored.txt";
        const auto restoredPath = inputPath.parent_path() / restoredName;

        compressFile(inputPath, compressedPath);
        decompressFile(compressedPath, restoredPath);

        const bool passed = filesEqual(inputPath, restoredPath);
        printTableRow(
            {
                pathToUtf8(inputPath.filename()),
                std::to_string(fs::file_size(inputPath)),
                std::to_string(fs::file_size(compressedPath)),
                passed ? "通过" : "失败",
            },
            widths,
            aligns);
        ++count;
    }

    printTableBorder(widths);
    std::cout << "测试样例数量：" << count << '\n';
}

void initializeSamples(const std::filesystem::path& sampleDirectory) {
    namespace fs = std::filesystem;

    if (!fs::exists(sampleDirectory) || !fs::is_directory(sampleDirectory)) {
        throw std::runtime_error("样例目录不存在：" + pathToUtf8(sampleDirectory));
    }

    int removedCount = 0;
    for (const auto& entry : fs::directory_iterator(sampleDirectory)) {
        if (!entry.is_regular_file()) {
            continue;
        }

        const auto path = entry.path();
        const bool isCompressedFile = path.extension() == ".hfm";
        const bool isRestoredFile = path.extension() == ".txt"
            && path.stem().string().find("_restored") != std::string::npos;

        if (isCompressedFile || isRestoredFile) {
            fs::remove(path);
            ++removedCount;
        }
    }

    std::cout << "\n初始化完成，已删除生成文件数量：" << removedCount << '\n'
              << "已保留 samples 目录下的原始 .txt 文档。\n";
}

} // namespace huffman
