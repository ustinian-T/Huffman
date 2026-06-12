#include "HuffmanInternal.h"

#include <algorithm>
#include <cstdio>
#include <iomanip>
#include <iostream>
#include <queue>
#include <sstream>
#include <stdexcept>

namespace huffman {
namespace {

struct NodeCompare {
    bool operator()(const Node* first, const Node* second) const {
        if (first->frequency == second->frequency) {
            return first->ch > second->ch;
        }
        return first->frequency > second->frequency;
    }
};

Node* addNode(TreeContext& context, Byte ch, UInt64 frequency, Node* left = nullptr, Node* right = nullptr) {
    context.nodes.push_back(std::make_unique<Node>(ch, frequency, left, right));
    return context.nodes.back().get();
}

void buildCodes(Node* node, std::uint64_t bits, std::uint8_t length, std::array<Code, 256>& codes) {
    if (node == nullptr) {
        return;
    }

    if (node->isLeaf()) {
        codes[node->ch] = length == 0 ? Code{0, 1} : Code{bits, length};
        return;
    }

    if (length == 64) {
        throw std::runtime_error("哈夫曼编码长度超过 64 位，无法使用快速位编码模式");
    }

    buildCodes(node->left, bits << 1, static_cast<std::uint8_t>(length + 1), codes);
    buildCodes(node->right, (bits << 1) | 1u, static_cast<std::uint8_t>(length + 1), codes);
}

std::size_t countNonAsciiBytes(const std::vector<Byte>& data) {
    return static_cast<std::size_t>(std::count_if(data.begin(), data.end(), [](Byte value) {
        return value > 127;
    }));
}

std::string nodeLabel(const Node* node, const std::array<Code, 256>& codes) {
    std::ostringstream output;
    if (node->isLeaf()) {
        output << "叶子 字符=" << displayChar(node->ch)
               << " ASCII=" << static_cast<int>(node->ch)
               << " 频次=" << node->frequency
               << " 编码=" << codeToString(codes[node->ch]);
    } else {
        output << "内部节点 频次=" << node->frequency;
    }
    return output.str();
}

void printTreeNode(
    const Node* node,
    const std::string& prefix,
    const std::string& edge,
    bool isLast,
    const std::array<Code, 256>& codes) {
    if (node == nullptr) {
        return;
    }

    std::cout << prefix << (isLast ? "`--" : "|--") << edge << " " << nodeLabel(node, codes) << '\n';
    const std::string childPrefix = prefix + (isLast ? "   " : "|  ");

    if (node->left != nullptr) {
        printTreeNode(node->left, childPrefix, "0", node->right == nullptr, codes);
    }
    if (node->right != nullptr) {
        printTreeNode(node->right, childPrefix, "1", true, codes);
    }
}

} // namespace

Node::Node(Byte value, UInt64 weight, Node* leftChild, Node* rightChild)
    : ch(value), frequency(weight), left(leftChild), right(rightChild) {}

bool Node::isLeaf() const {
    return left == nullptr && right == nullptr;
}

std::string pathToUtf8(const std::filesystem::path& path) {
    const auto text = path.u8string();
    return std::string(text.begin(), text.end());
}

std::vector<Byte> readFileBytes(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        throw std::runtime_error("无法打开文件：" + pathToUtf8(path));
    }

    input.seekg(0, std::ios::end);
    const auto size = input.tellg();
    input.seekg(0);

    std::vector<Byte> data(static_cast<std::size_t>(size));
    if (size > 0) {
        input.read(reinterpret_cast<char*>(data.data()), size);
    }
    return data;
}

std::array<UInt64, 256> countFrequencies(const std::vector<Byte>& data) {
    std::array<UInt64, 256> frequencies{};
    for (Byte value : data) {
        ++frequencies[value];
    }
    return frequencies;
}

TreeContext buildTree(const std::array<UInt64, 256>& frequencies) {
    TreeContext context;
    std::priority_queue<Node*, std::vector<Node*>, NodeCompare> queue;

    for (int i = 0; i < 256; ++i) {
        if (frequencies[i] > 0) {
            queue.push(addNode(context, static_cast<Byte>(i), frequencies[i]));
        }
    }

    if (queue.empty()) {
        return context;
    }

    if (queue.size() == 1) {
        Node* onlyNode = queue.top();
        queue.pop();
        context.root = addNode(context, 0, onlyNode->frequency, onlyNode, nullptr);
        return context;
    }

    while (queue.size() > 1) {
        Node* left = queue.top();
        queue.pop();

        Node* right = queue.top();
        queue.pop();

        queue.push(addNode(context, 0, left->frequency + right->frequency, left, right));
    }

    context.root = queue.top();
    return context;
}

void makeCodes(TreeContext& context) {
    buildCodes(context.root, 0, 0, context.codes);
}

void ensureRead(std::istream& input, char* buffer, std::streamsize size, const std::string& message) {
    if (!input.read(buffer, size)) {
        throw std::runtime_error(message);
    }
}

void writeUInt16(std::ofstream& output, std::uint16_t value) {
    const Byte bytes[] = {
        static_cast<Byte>((value >> 8) & 0xFFu),
        static_cast<Byte>(value & 0xFFu),
    };
    output.write(reinterpret_cast<const char*>(bytes), sizeof(bytes));
}

void writeUInt32(std::ofstream& output, std::uint32_t value) {
    const Byte bytes[] = {
        static_cast<Byte>((value >> 24) & 0xFFu),
        static_cast<Byte>((value >> 16) & 0xFFu),
        static_cast<Byte>((value >> 8) & 0xFFu),
        static_cast<Byte>(value & 0xFFu),
    };
    output.write(reinterpret_cast<const char*>(bytes), sizeof(bytes));
}

void writeUInt64(std::ofstream& output, std::uint64_t value) {
    Byte bytes[8]{};
    for (int i = 7; i >= 0; --i) {
        bytes[7 - i] = static_cast<Byte>((value >> (i * 8)) & 0xFFu);
    }
    output.write(reinterpret_cast<const char*>(bytes), sizeof(bytes));
}

std::uint16_t readUInt16(std::ifstream& input) {
    Byte bytes[2]{};
    ensureRead(input, reinterpret_cast<char*>(bytes), sizeof(bytes), "压缩文件头不完整");
    return static_cast<std::uint16_t>((static_cast<std::uint16_t>(bytes[0]) << 8) | bytes[1]);
}

std::uint32_t readUInt32(std::ifstream& input) {
    Byte bytes[4]{};
    ensureRead(input, reinterpret_cast<char*>(bytes), sizeof(bytes), "CRC32 校验值缺失");
    return (static_cast<std::uint32_t>(bytes[0]) << 24)
        | (static_cast<std::uint32_t>(bytes[1]) << 16)
        | (static_cast<std::uint32_t>(bytes[2]) << 8)
        | static_cast<std::uint32_t>(bytes[3]);
}

std::uint64_t readUInt64(std::ifstream& input) {
    Byte bytes[8]{};
    ensureRead(input, reinterpret_cast<char*>(bytes), sizeof(bytes), "压缩文件头不完整");

    std::uint64_t value = 0;
    for (Byte byte : bytes) {
        value = (value << 8) | byte;
    }
    return value;
}

std::uint32_t updateCrc32(std::uint32_t crc, Byte value) {
    crc ^= value;
    for (int i = 0; i < 8; ++i) {
        crc = (crc >> 1) ^ ((crc & 1u) ? kCrc32Polynomial : 0u);
    }
    return crc;
}

std::uint32_t calculateCrc32(const std::vector<Byte>& data) {
    std::uint32_t crc = kCrc32Initial;
    for (Byte value : data) {
        crc = updateCrc32(crc, value);
    }
    return ~crc;
}

std::uint16_t countUniqueChars(const std::array<UInt64, 256>& frequencies) {
    std::uint16_t uniqueCount = 0;
    for (UInt64 frequency : frequencies) {
        if (frequency > 0) {
            ++uniqueCount;
        }
    }
    return uniqueCount;
}

UInt64 calculateWpl(const std::array<UInt64, 256>& frequencies, const std::array<Code, 256>& codes) {
    UInt64 totalBits = 0;
    for (int i = 0; i < 256; ++i) {
        if (frequencies[i] > 0) {
            totalBits += frequencies[i] * codes[i].length;
        }
    }
    return totalBits;
}

std::string displayChar(Byte ch) {
    if (ch == '\n') {
        return "[换行\\n]";
    }
    if (ch == '\r') {
        return "[回车\\r]";
    }
    if (ch == '\t') {
        return "[制表\\t]";
    }
    if (ch == ' ') {
        return "[空格]";
    }
    if (ch >= 32 && ch < 127) {
        return std::string(1, static_cast<char>(ch));
    }

    char buffer[8];
    std::snprintf(buffer, sizeof(buffer), "0x%02X", ch);
    return buffer;
}

std::string codeToString(Code code) {
    std::string text;
    text.reserve(code.length);
    for (int bit = code.length - 1; bit >= 0; --bit) {
        text.push_back(((code.bits >> bit) & 1u) ? '1' : '0');
    }
    return text;
}

std::size_t utf8DisplayWidth(const std::string& text) {
    std::size_t width = 0;

    for (std::size_t i = 0; i < text.size();) {
        const auto lead = static_cast<unsigned char>(text[i]);
        char32_t codePoint = lead;
        std::size_t advance = 1;

        if ((lead & 0x80u) == 0) {
            codePoint = lead;
        } else if ((lead & 0xE0u) == 0xC0u && i + 1 < text.size()) {
            codePoint = ((lead & 0x1Fu) << 6)
                | (static_cast<unsigned char>(text[i + 1]) & 0x3Fu);
            advance = 2;
        } else if ((lead & 0xF0u) == 0xE0u && i + 2 < text.size()) {
            codePoint = ((lead & 0x0Fu) << 12)
                | ((static_cast<unsigned char>(text[i + 1]) & 0x3Fu) << 6)
                | (static_cast<unsigned char>(text[i + 2]) & 0x3Fu);
            advance = 3;
        } else if ((lead & 0xF8u) == 0xF0u && i + 3 < text.size()) {
            codePoint = ((lead & 0x07u) << 18)
                | ((static_cast<unsigned char>(text[i + 1]) & 0x3Fu) << 12)
                | ((static_cast<unsigned char>(text[i + 2]) & 0x3Fu) << 6)
                | (static_cast<unsigned char>(text[i + 3]) & 0x3Fu);
            advance = 4;
        }

        width += codePoint < 0x80 ? 1 : 2;
        i += advance;
    }

    return width;
}

std::string padDisplay(const std::string& text, std::size_t width, Align align) {
    const std::size_t currentWidth = utf8DisplayWidth(text);
    if (currentWidth >= width) {
        return text;
    }

    std::string spaces(width - currentWidth, ' ');
    return align == Align::Right ? spaces + text : text + spaces;
}

std::string formatPercent(double value) {
    std::ostringstream output;
    output << std::fixed << std::setprecision(2) << value << "%";
    return output.str();
}

void printTableBorder(const std::vector<std::size_t>& widths) {
    std::cout << '+';
    for (std::size_t width : widths) {
        std::cout << std::string(width + 2, '-') << '+';
    }
    std::cout << '\n';
}

void printTableRow(
    const std::vector<std::string>& cells,
    const std::vector<std::size_t>& widths,
    const std::vector<Align>& aligns) {
    std::cout << '|';
    for (std::size_t i = 0; i < cells.size(); ++i) {
        std::cout << ' ' << padDisplay(cells[i], widths[i], aligns[i]) << " |";
    }
    std::cout << '\n';
}

void printSourceSummary(const std::vector<Byte>& data, const std::array<UInt64, 256>& frequencies) {
    const auto nonAsciiCount = countNonAsciiBytes(data);

    std::cout << "\n文本基本信息\n"
              << "输入文本字节数：" << data.size() << '\n'
              << "不同字符数量：" << countUniqueChars(frequencies) << '\n'
              << "ASCII 编码检查：" << (nonAsciiCount == 0 ? "通过" : "未通过")
              << "，非 ASCII 字节数：" << nonAsciiCount << '\n'
              << "课程长度要求（不少于 3000 个字符）："
              << (data.size() >= 3000 ? "满足" : "未满足") << '\n';
}

void printFrequencyCodeTable(
    const std::vector<Byte>& data,
    const std::array<UInt64, 256>& frequencies,
    const std::array<Code, 256>& codes) {
    std::size_t codeWidth = utf8DisplayWidth("哈夫曼编码");
    for (int i = 0; i < 256; ++i) {
        if (frequencies[i] > 0) {
            codeWidth = std::max(codeWidth, utf8DisplayWidth(codeToString(codes[i])));
        }
    }

    const std::vector<std::size_t> widths = {10, 7, 10, 10, codeWidth};
    const std::vector<Align> aligns = {Align::Left, Align::Right, Align::Right, Align::Right, Align::Left};

    std::cout << "\n字符频率与哈夫曼编码表\n";
    printTableBorder(widths);
    printTableRow({"字符", "ASCII", "出现次数", "频率", "哈夫曼编码"}, widths, aligns);
    printTableBorder(widths);

    for (int i = 0; i < 256; ++i) {
        if (frequencies[i] == 0) {
            continue;
        }

        const double percent = static_cast<double>(frequencies[i]) * 100.0 / static_cast<double>(data.size());
        printTableRow(
            {
                displayChar(static_cast<Byte>(i)),
                std::to_string(i),
                std::to_string(frequencies[i]),
                formatPercent(percent),
                codeToString(codes[i]),
            },
            widths,
            aligns);
    }

    printTableBorder(widths);
}

void printHuffmanTree(Node* root, const std::array<Code, 256>& codes) {
    std::cout << "\n哈夫曼树结构（左分支为 0，右分支为 1）\n";
    if (root == nullptr) {
        std::cout << "当前文本没有可展示的字符。\n";
        return;
    }

    std::cout << "[根] " << nodeLabel(root, codes) << '\n';
    if (root->left != nullptr) {
        printTreeNode(root->left, "", "0", root->right == nullptr, codes);
    }
    if (root->right != nullptr) {
        printTreeNode(root->right, "", "1", true, codes);
    }
}

void writeCompressedData(std::ofstream& output, const std::vector<Byte>& data, const std::array<Code, 256>& codes) {
    Byte buffer = 0;
    int bitCount = 0;

    for (Byte ch : data) {
        const Code code = codes[ch];
        for (int bit = code.length - 1; bit >= 0; --bit) {
            buffer = static_cast<Byte>((buffer << 1) | ((code.bits >> bit) & 1u));
            ++bitCount;

            if (bitCount == 8) {
                output.write(reinterpret_cast<const char*>(&buffer), 1);
                buffer = 0;
                bitCount = 0;
            }
        }
    }

    if (bitCount > 0) {
        buffer = static_cast<Byte>(buffer << (8 - bitCount));
        output.write(reinterpret_cast<const char*>(&buffer), 1);
    }
}

void writeDecodedByte(std::ofstream& output, Byte value, std::uint64_t& written, std::uint32_t& crc) {
    output.write(reinterpret_cast<const char*>(&value), 1);
    ++written;
    crc = updateCrc32(crc, value);
}

void verifyCrc32(std::ifstream& input, std::uint32_t calculatedCrc) {
    const std::uint32_t storedCrc = readUInt32(input);
    if (storedCrc != calculatedCrc) {
        throw std::runtime_error("CRC32 校验失败，压缩文件可能已损坏");
    }
}

} // namespace huffman
