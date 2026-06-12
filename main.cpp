#include "HuffmanCodec.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#define NOMINMAX
#include <windows.h>
#include <commdlg.h>

#pragma comment(lib, "Comdlg32.lib")

namespace {

std::string pathToUtf8(const std::filesystem::path& path) {
    const auto text = path.u8string();
    return std::string(text.begin(), text.end());
}

std::optional<std::filesystem::path> openFileDialog(const wchar_t* title, const wchar_t* filter) {
    std::array<wchar_t, 32768> fileName{};
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = GetConsoleWindow();
    dialog.lpstrFile = fileName.data();
    dialog.nMaxFile = static_cast<DWORD>(fileName.size());
    dialog.lpstrFilter = filter;
    dialog.nFilterIndex = 1;
    dialog.lpstrTitle = title;
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

    if (GetOpenFileNameW(&dialog)) {
        return std::filesystem::path(fileName.data());
    }
    return std::nullopt;
}

std::optional<std::filesystem::path> saveFileDialog(
    const wchar_t* title,
    const wchar_t* filter,
    const std::filesystem::path& defaultPath,
    const wchar_t* defaultExt) {
    std::array<wchar_t, 32768> fileName{};
    const std::wstring wideDefault = defaultPath.wstring();
    const auto copyLength = std::min(wideDefault.size(), fileName.size() - 1);
    std::copy_n(wideDefault.c_str(), copyLength, fileName.data());

    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = GetConsoleWindow();
    dialog.lpstrFile = fileName.data();
    dialog.nMaxFile = static_cast<DWORD>(fileName.size());
    dialog.lpstrFilter = filter;
    dialog.nFilterIndex = 1;
    dialog.lpstrTitle = title;
    dialog.lpstrDefExt = defaultExt;
    dialog.Flags = OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;

    if (GetSaveFileNameW(&dialog)) {
        return std::filesystem::path(fileName.data());
    }
    return std::nullopt;
}

std::filesystem::path makePathFromUtf8(std::string path) {
    if (path.size() > 1 && path.front() == '"' && path.back() == '"') {
        path = path.substr(1, path.size() - 2);
    }

    const int wideSize = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path.c_str(), -1, nullptr, 0);
    if (wideSize <= 0) {
        return std::filesystem::path(path);
    }

    std::wstring widePath(static_cast<std::size_t>(wideSize), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path.c_str(), -1, widePath.data(), wideSize);
    widePath.pop_back();
    return std::filesystem::path(widePath);
}

std::filesystem::path readPath(const char* prompt) {
    std::cout << prompt;

    std::string path;
    std::getline(std::cin, path);

    if (path.size() > 1 && path.front() == '"' && path.back() == '"') {
        path = path.substr(1, path.size() - 2);
    }
    return makePathFromUtf8(path);
}

std::filesystem::path chooseInputFile(const char* prompt, const wchar_t* title, const wchar_t* filter) {
    std::cout << '\n' << prompt << '\n';
    if (const auto selected = openFileDialog(title, filter)) {
        std::cout << "已选择：" << pathToUtf8(*selected) << '\n';
        return *selected;
    }

    const auto manualPath = readPath("未选择文件，请粘贴文件路径（直接回车取消）：");
    if (manualPath.empty()) {
        throw std::runtime_error("已取消操作");
    }
    return manualPath;
}

std::filesystem::path chooseOutputFile(
    const char* prompt,
    const wchar_t* title,
    const wchar_t* filter,
    const std::filesystem::path& defaultPath,
    const wchar_t* defaultExt) {
    std::cout << '\n' << prompt << '\n'
              << "默认路径：" << pathToUtf8(defaultPath) << '\n';

    if (const auto selected = saveFileDialog(title, filter, defaultPath, defaultExt)) {
        std::cout << "保存到：" << pathToUtf8(*selected) << '\n';
        return *selected;
    }

    std::cout << "未选择保存位置，使用默认路径。\n";
    return defaultPath;
}

void waitForEnter() {
    std::cout << "\n按 Enter 键继续...";
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
}

void printMenu() {
    std::cout << "\n+============================================================================+\n"
              << "|                           哈夫曼编码压缩系统                               |\n"
              << "|                                操作台                                      |\n"
              << "+============================================================================+\n"
              << "| 1. 选择 ASCII 英文文本并压缩                                                |\n"
              << "| 2. 选择 .hfm 压缩文件并解压                                                 |\n"
              << "| 3. 查看字符频率、哈夫曼编码和哈夫曼树                                       |\n"
              << "| 4. 运行 samples 样例自动测试                                                |\n"
              << "| 5. 初始化样例文件                                                           |\n"
              << "| 6. 退出系统                                                                 |\n"
              << "+----------------------------------------------------------------------------+\n"
              << "请选择：";
}

int readMenuOption() {
    int option = 0;
    if (!(std::cin >> option)) {
        std::cin.clear();
    }
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    return option;
}

void handleCompress() {
    const auto inputPath = chooseInputFile(
        "请选择要压缩的 ASCII 英文文本文件。",
        L"选择要压缩的 ASCII 英文文本文件",
        L"文本文件 (*.txt)\0*.txt\0所有文件 (*.*)\0*.*\0");

    auto defaultOutputPath = inputPath;
    defaultOutputPath.replace_extension(".hfm");
    const auto outputPath = chooseOutputFile(
        "请选择压缩文件保存位置；取消对话框将使用默认路径。",
        L"保存哈夫曼压缩文件",
        L"哈夫曼压缩文件 (*.hfm)\0*.hfm\0所有文件 (*.*)\0*.*\0",
        defaultOutputPath,
        L"hfm");

    huffman::compressFile(inputPath, outputPath);
}

void handleDecompress() {
    const auto inputPath = chooseInputFile(
        "请选择要解压的 .hfm 文件。",
        L"选择要解压的哈夫曼压缩文件",
        L"哈夫曼压缩文件 (*.hfm)\0*.hfm\0所有文件 (*.*)\0*.*\0");

    auto defaultOutputPath = inputPath;
    defaultOutputPath.replace_extension(".restored.txt");
    const auto outputPath = chooseOutputFile(
        "请选择还原文本保存位置；取消对话框将使用默认路径。",
        L"保存解压后的 ASCII 文本文件",
        L"文本文件 (*.txt)\0*.txt\0所有文件 (*.*)\0*.*\0",
        defaultOutputPath,
        L"txt");

    huffman::decompressFile(inputPath, outputPath);
}

void handleAnalysisReport() {
    const auto inputPath = chooseInputFile(
        "请选择要统计和展示哈夫曼树的 ASCII 英文文本文件。",
        L"选择要分析的 ASCII 英文文本文件",
        L"文本文件 (*.txt)\0*.txt\0所有文件 (*.*)\0*.*\0");

    huffman::printAnalysisReport(inputPath);
}

bool dispatchMenuOption(int option) {
    switch (option) {
    case 1:
        handleCompress();
        waitForEnter();
        return true;
    case 2:
        handleDecompress();
        waitForEnter();
        return true;
    case 3:
        handleAnalysisReport();
        waitForEnter();
        return true;
    case 4:
        huffman::runSampleTests();
        waitForEnter();
        return true;
    case 5:
        huffman::initializeSamples();
        waitForEnter();
        return true;
    case 6:
        return false;
    default:
        std::cout << "\n无效选项，请重新输入。\n";
        return true;
    }
}

} // namespace

int main() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    bool running = true;
    while (running) {
        printMenu();
        const int option = readMenuOption();

        try {
            running = dispatchMenuOption(option);
        } catch (const std::exception& error) {
            std::cout << "\n错误：" << error.what() << '\n';
            waitForEnter();
        }
    }

    return 0;
}
