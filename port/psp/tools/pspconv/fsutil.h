// File helpers for the converter. Paths are UTF-8 everywhere; on Windows
// they're turned into UTF-16 for the system calls, so game folders with
// non-English names work.
#pragma once

#include <stdio.h>
#include <stdint.h>
#include <string>
#include <vector>

namespace fs {

struct Entry {
	std::string name;
	bool isDir;
	int64_t size;
};

std::string join(const std::string &a, const std::string &b);
std::string lower(std::string s);
bool endsWithNoCase(const std::string &s, const char *suffix);

FILE *open(const std::string &path, const char *mode);
bool exists(const std::string &path);
bool isDir(const std::string &path);
int64_t size(const std::string &path);	// -1 when missing
bool makeDirs(const std::string &path);
bool list(const std::string &dir, std::vector<Entry> &out);
// the name of the entry of dir that matches name ignoring case ("" when none)
std::string findNoCase(const std::string &dir, const std::string &name);
// dir/rel with every part matched ignoring case ("" when some part is missing)
std::string resolveNoCase(const std::string &dir, const std::string &rel);

bool readAll(const std::string &path, std::vector<uint8_t> &buf);
bool writeAll(const std::string &path, const std::vector<uint8_t> &buf);
bool writeAll(const std::string &path, const uint8_t *data, size_t n);
// copies in 1 MB pieces; onBytes is called after each piece
bool copy(const std::string &src, const std::string &dst, void (*onBytes)(void *, int64_t) = nullptr, void *user = nullptr);
// same folder, ignoring case and trailing slashes; or child inside parent
bool samePath(const std::string &a, const std::string &b);
// deletes a file / a folder with everything in it
bool removeFile(const std::string &path);
bool removeTree(const std::string &dir);
bool isInside(const std::string &child, const std::string &parent);

}
