#pragma once

#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>

inline std::string language_file_path(const std::string &relative_path) {
    return (std::filesystem::path(LANGUAGE_TEST_DIR) / relative_path).string();
}

inline std::string read_language_file(const std::string &relative_path) {
    std::ifstream file(language_file_path(relative_path));
    if (!file)
        throw std::runtime_error(
            "cannot open language test file: " + relative_path
        );
    std::ostringstream contents;
    contents << file.rdbuf();
    return contents.str();
}
