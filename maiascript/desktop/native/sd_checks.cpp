#include "sd.hpp"
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>

namespace fs = std::filesystem;
using desktop::SdRoot;

static void check(bool ok, const char *message) {
    if (!ok) throw std::runtime_error(message);
}

int main() try {
    auto base = fs::temp_directory_path()/("maia-sd-"+std::to_string(std::random_device{}()));
    check(fs::create_directory(base),"Cannot create private test directory");
    struct Cleanup {
        fs::path dir;
        ~Cleanup() { std::error_code ec; fs::remove_all(dir,ec); }
    } cleanup{base};
    auto card = base/"card";
    fs::create_directories(card/"dir");
    std::ofstream(base/"outside") << "private";
    auto utf8 = card.u8string();
    std::string path(utf8.begin(),utf8.end());
    SdRoot sd(path,false), ro(path,true);
    char buf[8]{};
    check(sd.write("/sd/dir/a","12345678")==8,"Create");
    check(ro.read("/sd/dir/a",buf,4,false)==3 && std::string(buf)=="123","Bounded read");
    check(ro.read("/sd/dir/a",buf,8,true)<0,"Truncated whole file");
    check(ro.write("/sd/dir/a","")<0 && ro.remove("/sd/dir/a")<0,"Read-only mount");
    check(sd.write("/sd/dir/a","abc")==3,"Replace");
    fs::create_directory(card/"dir/a.saving");
    check(sd.write("/sd/dir/a","bad")<0 && fs::exists(card/"dir/a.saving"),"Occupied staging area");
    check(sd.read("/sd/dir/a",buf,8,true)==3 && std::string(buf)=="abc","Preserve old file");
    for (const char *p : {"/sd/../outside","/sd/dir/../../outside","/sd/./dir",
                          "/sd//dir","/sd/..\\outside","/sd/C:drive","/sd/dir/a:stream",
                          "/sdx/dir","dir/a","/sd/dir/a.","/sd/dir/a "}) {
        check(!sd.exists(p) && sd.read(p,buf,8,false)<0 && sd.list(p).empty() &&
              sd.write(p,"bad")<0 && sd.remove(p)<0,p);
    }
    check(sd.remove("/sd")<0 && sd.remove("/sd/dir/a.saving")<0,"Directory removal");
    check(sd.write("/sd","bad")<0 && sd.write("/sd/dir","bad")<0,"Directory overwrite");
    std::error_code ec;
    fs::create_directory_symlink(base,card/"link",ec);
#ifndef _WIN32
    check(!ec,"Create symlink");
#endif
    if (!ec) {
        check(!sd.exists("/sd/link/outside") && sd.list("/sd/link").empty() &&
              sd.write("/sd/link/outside","bad")<0 && sd.remove("/sd/link/outside")<0,"Directory link");
        fs::create_symlink(base/"outside",card/"alias");
        check(sd.read("/sd/alias",buf,8,false)<0 && sd.write("/sd/alias","bad")<0,"File link");
        fs::remove(card/"link");
        fs::remove(card/"alias");
    }
    fs::create_hard_link(base/"outside",card/"hard",ec);
    if (!ec) check(!sd.exists("/sd/hard") && sd.remove("/sd/hard")<0,"Hard link");
    check(sd.list("/sd").size()==1,"Filtered directory entries");
    check(sd.remove("/sd/dir/a")==0 && !sd.exists("/sd/dir/a"),"Remove file");
    fs::rename(card,base/"old");
    fs::create_directory(card);
    check(!sd.exists("/sd") && sd.write("/sd/other","bad")<0,"Replaced mount");
    std::cout << "PASS SD storage boundaries and replacement\n";
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
