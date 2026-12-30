#include "Core/FileManager.h"

#include <algorithm>
#include <fstream>
#include <iostream>

void FileManager::addSource(const std::string& name, const std::string& folder, bool writable) {
    sources.push_back({ clean(name), clean(folder), writable });
}

void FileManager::scan() {
    for (auto& [path, record] : records) record.missing = true;

    for (const FileSource& source : sources) {
        std::error_code error;
        std::filesystem::recursive_directory_iterator it(source.folder, error), end;
        for (; !error && it != end; it.increment(error)) {
            std::error_code fileError;   // a file can disappear while we look at it
            if (!it->is_regular_file(fileError)) continue;

            const std::string inside = it->path().lexically_relative(source.folder).generic_string();
            FileRecord& record = records[source.name + "/" + inside];
            record.disk     = it->path();
            record.size     = it->file_size(fileError);
            record.modified = it->last_write_time(fileError);
            record.missing  = false;
        }
        if (error) std::cout << "[Files] cannot look in " << source.folder.string() << ": " << error.message() << "\n";
    }

    // forget deleted files, but keep the ones something asked for: those are worth showing
    std::erase_if(records, [](const auto& entry) { return entry.second.missing && entry.second.reads == 0; });
}

bool FileManager::read(const std::string& path, std::string& out, const std::string& user) {
    const std::string name = clean(path);

    auto asking = records.find(clean(user));
    if (asking != records.end()) asking->second.uses.insert(name);

    if (!records.contains(name)) scan();   // maybe it's new. Only once: after this it has a record

    FileRecord& record = records[name];
    record.reads++;
    if (record.missing) {
        std::cout << "[Files] not found: " << name << "\n";
        return false;
    }

    std::ifstream file(record.disk, std::ios::binary | std::ios::ate);   // ate = start at the end, to know the size
    if (!file) {
        std::cout << "[Files] cannot open: " << name << "\n";
        return false;
    }
    out.resize((size_t)file.tellg());
    file.seekg(0);
    file.read(out.data(), (std::streamsize)out.size());
    return (bool)file;
}

bool FileManager::write(const std::string& path, const std::string& bytes) {
    const std::string name = clean(path);
    const std::filesystem::path disk = writePath(name);
    if (disk.empty()) {
        std::cout << "[Files] not allowed to write: " << name << "\n";
        return false;
    }

    std::error_code error;
    std::filesystem::create_directories(disk.parent_path(), error);

    std::filesystem::path temp = disk;
    temp += ".tmp";
    std::ofstream file(temp, std::ios::binary);
    file.write(bytes.data(), (std::streamsize)bytes.size());
    file.close();   // before the swap: Windows can't rename an open file
    if (file) std::filesystem::rename(temp, disk, error);
    if (!file || error) {
        std::cout << "[Files] cannot write: " << name << "\n";
        std::filesystem::remove(temp, error);
        return false;
    }
    scan();
    return true;
}

bool FileManager::move(const std::string& from, const std::string& to) {
    const std::string oldName = clean(from);
    const std::string newName = clean(to);
    const std::filesystem::path disk = writePath(newName);
    if (!canChange(oldName) || disk.empty()) {
        std::cout << "[Files] not allowed to move: " << oldName << " -> " << newName << "\n";
        return false;
    }

    // on Windows note.txt and Note.txt are the same file, changing only the capitals is fine
    const std::filesystem::path oldDisk = records[oldName].disk;
    std::error_code error;
    const bool taken = exists(newName) || std::filesystem::exists(disk, error);
    if (taken && !std::filesystem::equivalent(oldDisk, disk, error)) {
        std::cout << "[Files] already exists: " << newName << "\n";
        return false;
    }

    std::filesystem::create_directories(disk.parent_path(), error);
    std::filesystem::rename(oldDisk, disk, error);
    if (error) {
        std::cout << "[Files] cannot move: " << oldName << ": " << error.message() << "\n";
        return false;
    }

    // these files still have the old path written inside them
    for (const std::string& user : usedBy(oldName))
        std::cout << "[Files] " << user << " still points to " << oldName << "\n";

    const FileRecord old = records[oldName];
    records.erase(oldName);
    scan();
    records[newName].reads = old.reads;
    records[newName].uses  = old.uses;
    return true;
}

bool FileManager::remove(const std::string& path) {
    const std::string name = clean(path);
    std::error_code error;
    if (!canChange(name) || !std::filesystem::remove(records[name].disk, error)) {
        std::cout << "[Files] cannot remove: " << name << "\n";
        return false;
    }
    records.erase(name);
    scan();   // an older source can have the same file, then that one is back
    return true;
}

bool FileManager::exists(const std::string& path) const {
    auto it = records.find(clean(path));
    return it != records.end() && !it->second.missing;
}

std::vector<std::string> FileManager::list(const std::string& folder) const {
    std::string start = clean(folder);
    if (!start.ends_with("/")) start += "/";

    std::vector<std::string> found;
    for (const auto& [path, record] : records) {
        if (record.missing || !path.starts_with(start)) continue;
        const size_t slash = path.find('/', start.size());
        const std::string child = slash == std::string::npos ? path : path.substr(0, slash + 1);
        if (found.empty() || found.back() != child) found.push_back(child);   // records are sorted, repeats sit together
    }
    return found;
}

std::vector<std::string> FileManager::usedBy(const std::string& path) const {
    const std::string name = clean(path);
    std::vector<std::string> found;
    for (const auto& [user, record] : records)
        if (record.uses.contains(name)) found.push_back(user);
    return found;
}

std::filesystem::path FileManager::writePath(const std::string& name) const {
    for (size_t i = sources.size(); i-- > 0; ) {   // the last one added wins
        const std::string start = sources[i].name + "/";
        if (sources[i].writable && name.starts_with(start) && name.size() > start.size())
            return sources[i].folder.generic_string() + "/" + name.substr(start.size());
    }
    return {};
}

bool FileManager::canChange(const std::string& name) const {
    std::error_code error;
    return exists(name) && std::filesystem::equivalent(records.at(name).disk, writePath(name), error);
}

std::string FileManager::clean(const std::string& path) {
    std::string s = path;
    std::replace(s.begin(), s.end(), '\\', '/');   // Linux doesn't see \ as a separator
    return std::filesystem::path(s).lexically_normal().generic_string();
}
