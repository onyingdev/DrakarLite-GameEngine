#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

// a named folder. "assets/models/x.gltf" is looked for in the source called "assets"
struct FileSource {
    std::string name;
    std::filesystem::path folder;   // where it really is on disk
    bool writable = false;
};

// everything known about one file
struct FileRecord {
    std::filesystem::path disk;     // the real file
    std::uintmax_t size = 0;
    std::filesystem::file_time_type modified;
    int  reads   = 0;               // times it was asked for
    bool missing = true;            // until a scan finds it
    std::set<std::string> uses;     // files it asked for: Cube.gltf -> Cube.bin, textures
};

// every file goes through here, so the records always know about it
struct FileManager {
    std::vector<FileSource> sources;             // the last one added wins, so a mod can replace a file
    std::map<std::string, FileRecord> records;   // "assets/models/x.gltf" -> its record

    // tells the manager where files live. Once per folder when the engine starts, then call scan
    //   files.addSource("assets", "assets", true);   // true = we may change files in it
    //   files.addSource("assets", "mods/snow");      // a mod: its files replace ours, read-only
    void addSource(const std::string& name, const std::string& folder, bool writable = false);

    // looks through every source and updates the records. After addSource, or when files changed outside the engine
    // write, move and remove already call it
    //   files.scan();
    void scan();

    // loads a whole file into out, text or binary. False when it isn't there, so always check it
    // user = the file that needs this one, leave it out when no file does
    //   std::string text;
    //   if (!files.read("assets/shaders/basic.fs", text)) return;
    //   files.read("assets/models/Cube/Cube.bin", bytes, "assets/models/Cube/Cube.gltf");
    bool read(const std::string& path, std::string& out, const std::string& user = "");

    // saves a file, new or existing. Makes the folders too. For scenes, settings and save games
    //   files.write("assets/scenes/level1.scene", text);
    // writes a second file first, then swaps it in. So a crash halfway never leaves a broken file
    bool write(const std::string& path, const std::string& bytes);

    // moves or renames one file. Never replaces another file. For the files panel
    //   files.move("assets/car.png", "assets/textures/car.png");   // move
    //   files.move("assets/car.png", "assets/taxi.png");           // rename
    bool move(const std::string& from, const std::string& to);

    // deletes one file, for good. The editor should ask first, and can show usedBy in the question
    //   files.remove("assets/old.png");
    bool remove(const std::string& path);

    // is the file there? Only looks in the records, so it's quick and doesn't count as a read
    //   if (files.exists("user/save1.yaml")) showContinueButton();
    bool exists(const std::string& path) const;

    // what is directly in a folder, to draw a files panel. Folders inside it end with /
    //   for (const std::string& path : files.list("assets/models")) ...   // "assets/models/Cube/"
    std::vector<std::string> list(const std::string& folder) const;

    // which files need this one, to warn before a move or remove. Only knows files read since the start
    //   files.usedBy("assets/models/Cube/Cube.bin");   // { "assets/models/Cube/Cube.gltf" }
    std::vector<std::string> usedBy(const std::string& path) const;

    // ----- inside, only the functions above need these

    // where a file goes on disk. Empty when no writable source has that name, so ../ can't leave the folder
    //   writePath("assets/a.png")   // the real path, ready to open
    std::filesystem::path writePath(const std::string& name) const;

    // asked by move and remove before they touch anything
    // false for a missing file, and for one that comes from a read-only source like a mod
    bool canChange(const std::string& name) const;

    // Windows accepts / and \, Linux only /. So everything becomes / before it's looked up or opened
    // every function calls it first, so callers can write a path either way
    // one spelling per file: "assets\\models/../x.png" -> "assets/x.png"
    static std::string clean(const std::string& path);
};
