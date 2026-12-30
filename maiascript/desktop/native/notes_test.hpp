#pragma once
#include "runtime.hpp"
#include <filesystem>
#include <fstream>
#include <iterator>
#include <iostream>
#include <random>
#include <stdexcept>

namespace desktop {
// The test owns only the files inside a freshly created temporary directory.
inline int testNotes(const Image &image, int (*runApp)(const Image &,const char *,const char *)) {
    namespace fs = std::filesystem;
    auto root = fs::temp_directory_path() / ("maia-notes-"+std::to_string(std::random_device{}()));
    if (!fs::create_directory(root)) throw std::runtime_error("Cannot isolate Notes test");
    struct Cleanup {
        fs::path dir;
        ~Cleanup() {
            std::error_code error;
            fs::remove(dir/"notes.txt.saving",error);
            fs::remove(dir/"notes.txt",error);
            fs::remove(dir,error);
        }
    } cleanup{root};
    auto encoded = (root/"notes.txt").u8string();
    // Filesystem UTF-8 strings use char8_t on C++20 toolchains.
    std::string path(encoded.begin(),encoded.end());
    auto write = [&](const std::string &value) {
        std::ofstream out(fs::u8path(path),std::ios::binary);
        out << value;
        out.close();
        if (!out) throw std::runtime_error("Cannot prepare temporary note");
    };
    auto check = [&](const std::string &expected) {
        std::ifstream in(fs::u8path(path),std::ios::binary);
        if (std::string(std::istreambuf_iterator<char>(in),{})!=expected)
            throw std::runtime_error("Unexpected saved note");
    };
    write("ac");
    auto occupied = root/"notes.txt.saving";
    fs::create_directory(occupied);
    if (runApp(image,"--failed-save-test",path.c_str())) return 1;
    check("ac");
    if (!fs::remove(occupied)) throw std::runtime_error("Save reused another writer's directory");
    if (runApp(image,"--edit-test",path.c_str())) return 1;
    check("abc\n");
    if (runApp(image,"--reopen-test",path.c_str())) return 1;
    for (auto &invalid : {std::string(2049,'a'),std::string("a\0b",3)}) {
        write(invalid);
        try {
            runApp(image,"--reopen-test",path.c_str());
        } catch (const std::runtime_error &error) {
            if (std::string(error.what())!="Application exited before app.run") throw;
            check(invalid);
            continue;
        }
        throw std::runtime_error("Invalid note was accepted");
    }
    std::cout << "PASS: Notes save failure, edit, replace, reopen and invalid input\n";
    return 0;
}
}
