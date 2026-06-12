#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <istream>
#include <memory>
#include <string>
#include <vector>

namespace huffman {

using Byte = unsigned char;
using UInt64 = std::uint64_t;

inline constexpr char kMagic[] = {'H', 'F', 'M', '2'};
inline constexpr std::uint32_t kCrc32Initial = 0xFFFFFFFFu;
inline constexpr std::uint32_t kCrc32Polynomial = 0xEDB88320u;

struct Code {
    std::uint64_t bits{};
    std::uint8_t length{};
};

struct Node {
    Byte ch{};
    UInt64 frequency{};
    Node* left{};
    Node* right{};

    Node(Byte value, UInt64 weight, Node* leftChild = nullptr, Node* rightChild = nullptr);
    bool isLeaf() const;
};

struct TreeContext {
    Node* root{};
    std::vector<std::unique_ptr<Node>> nodes;
    std::array<Code, 256> codes{};
};

enum class Align {
    Left,
    Right
};

std::string pathToUtf8(const std::filesystem::path& path);
std::vector<Byte> readFileBytes(const std::filesystem::path& path);
std::array<UInt64, 256> countFrequencies(const std::vector<Byte>& data);
TreeContext buildTree(const std::array<UInt64, 256>& frequencies);
void makeCodes(TreeContext& context);

void ensureRead(std::istream& input, char* buffer, std::streamsize size, const std::string& message);
void writeUInt16(std::ofstream& output, std::uint16_t value);
void writeUInt32(std::ofstream& output, std::uint32_t value);
void writeUInt64(std::ofstream& output, std::uint64_t value);
std::uint16_t readUInt16(std::ifstream& input);
std::uint32_t readUInt32(std::ifstream& input);
std::uint64_t readUInt64(std::ifstream& input);

std::uint32_t updateCrc32(std::uint32_t crc, Byte value);
std::uint32_t calculateCrc32(const std::vector<Byte>& data);
std::uint16_t countUniqueChars(const std::array<UInt64, 256>& frequencies);
UInt64 calculateWpl(const std::array<UInt64, 256>& frequencies, const std::array<Code, 256>& codes);

std::string displayChar(Byte ch);
std::string codeToString(Code code);
std::size_t utf8DisplayWidth(const std::string& text);
std::string padDisplay(const std::string& text, std::size_t width, Align align = Align::Left);
std::string formatPercent(double value);
void printTableBorder(const std::vector<std::size_t>& widths);
void printTableRow(
    const std::vector<std::string>& cells,
    const std::vector<std::size_t>& widths,
    const std::vector<Align>& aligns);

void printSourceSummary(const std::vector<Byte>& data, const std::array<UInt64, 256>& frequencies);
void printFrequencyCodeTable(
    const std::vector<Byte>& data,
    const std::array<UInt64, 256>& frequencies,
    const std::array<Code, 256>& codes);
void printHuffmanTree(Node* root, const std::array<Code, 256>& codes);

void writeCompressedData(std::ofstream& output, const std::vector<Byte>& data, const std::array<Code, 256>& codes);
void writeDecodedByte(std::ofstream& output, Byte value, std::uint64_t& written, std::uint32_t& crc);
void verifyCrc32(std::ifstream& input, std::uint32_t calculatedCrc);

} // namespace huffman
