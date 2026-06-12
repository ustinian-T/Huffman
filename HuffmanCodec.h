#pragma once

#include <filesystem>
#include <string>

namespace huffman {

void compressFile(const std::filesystem::path& inputPath, const std::filesystem::path& outputPath);
void decompressFile(const std::filesystem::path& inputPath, const std::filesystem::path& outputPath);
void printAnalysisReport(const std::filesystem::path& inputPath);
void printCodeTable(const std::filesystem::path& inputPath);
void runSampleTests(const std::filesystem::path& sampleDirectory = "samples");
void initializeSamples(const std::filesystem::path& sampleDirectory = "samples");
bool filesEqual(const std::filesystem::path& first, const std::filesystem::path& second);

} // namespace huffman
