#include "fsutil.h"

#include <ctype.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#else
#include <dirent.h>
#include <unistd.h>
#endif

namespace fs {

#ifdef _WIN32
static std::wstring
wide(const std::string &s)
{
	if(s.empty())
		return std::wstring();
	int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
	std::wstring w(n, L'\0');
	MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
	// long paths (\\?\) aren't needed: the game's paths are short
	return w;
}

static std::string
narrow(const wchar_t *w)
{
	int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
	if(n <= 1)
		return std::string();
	std::string s(n - 1, '\0');
	WideCharToMultiByte(CP_UTF8, 0, w, -1, &s[0], n, nullptr, nullptr);
	return s;
}
#endif

std::string
join(const std::string &a, const std::string &b)
{
	if(a.empty())
		return b;
	if(b.empty())
		return a;
	char last = a[a.size()-1];
	if(last == '/' || last == '\\')
		return a + b;
#ifdef _WIN32
	return a + "\\" + b;
#else
	return a + "/" + b;
#endif
}

std::string
lower(std::string s)
{
	for(auto &c : s)
		c = (char)tolower((unsigned char)c);
	return s;
}

bool
endsWithNoCase(const std::string &s, const char *suffix)
{
	size_t n = strlen(suffix);
	return s.size() >= n && lower(s.substr(s.size()-n)) == lower(suffix);
}

FILE *
open(const std::string &path, const char *mode)
{
#ifdef _WIN32
	std::wstring m;
	for(const char *p = mode; *p; p++)
		m += (wchar_t)*p;
	return _wfopen(wide(path).c_str(), m.c_str());
#else
	return fopen(path.c_str(), mode);
#endif
}

bool
exists(const std::string &path)
{
#ifdef _WIN32
	return GetFileAttributesW(wide(path).c_str()) != INVALID_FILE_ATTRIBUTES;
#else
	struct stat st;
	return stat(path.c_str(), &st) == 0;
#endif
}

bool
isDir(const std::string &path)
{
#ifdef _WIN32
	DWORD a = GetFileAttributesW(wide(path).c_str());
	return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
#else
	struct stat st;
	return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
#endif
}

int64_t
size(const std::string &path)
{
#ifdef _WIN32
	WIN32_FILE_ATTRIBUTE_DATA d;
	if(!GetFileAttributesExW(wide(path).c_str(), GetFileExInfoStandard, &d))
		return -1;
	return ((int64_t)d.nFileSizeHigh << 32) | d.nFileSizeLow;
#else
	struct stat st;
	if(stat(path.c_str(), &st) != 0)
		return -1;
	return (int64_t)st.st_size;
#endif
}

bool
makeDirs(const std::string &path)
{
	if(path.empty() || isDir(path))
		return true;
	size_t cut = path.find_last_of("/\\");
	if(cut != std::string::npos && cut > 0){
		std::string parent = path.substr(0, cut);
		// (a drive like "C:" exists already)
		if(!(parent.size() == 2 && parent[1] == ':') && !makeDirs(parent))
			return false;
	}
#ifdef _WIN32
	if(CreateDirectoryW(wide(path).c_str(), nullptr))
		return true;
	return GetLastError() == ERROR_ALREADY_EXISTS;
#else
	return mkdir(path.c_str(), 0755) == 0 || isDir(path);
#endif
}

bool
list(const std::string &dir, std::vector<Entry> &out)
{
	out.clear();
#ifdef _WIN32
	WIN32_FIND_DATAW fd;
	HANDLE h = FindFirstFileW(wide(join(dir, "*")).c_str(), &fd);
	if(h == INVALID_HANDLE_VALUE)
		return false;
	do{
		if(wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0)
			continue;
		Entry e;
		e.name = narrow(fd.cFileName);
		e.isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
		e.size = ((int64_t)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
		out.push_back(e);
	}while(FindNextFileW(h, &fd));
	FindClose(h);
	return true;
#else
	DIR *d = opendir(dir.c_str());
	if(d == nullptr)
		return false;
	while(struct dirent *de = readdir(d)){
		if(strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
			continue;
		Entry e;
		e.name = de->d_name;
		std::string p = join(dir, e.name);
		e.isDir = isDir(p);
		e.size = e.isDir ? 0 : size(p);
		out.push_back(e);
	}
	closedir(d);
	return true;
#endif
}

std::string
findNoCase(const std::string &dir, const std::string &name)
{
	std::vector<Entry> entries;
	if(!list(dir, entries))
		return std::string();
	std::string want = lower(name);
	for(auto &e : entries)
		if(lower(e.name) == want)
			return e.name;
	return std::string();
}

std::string
resolveNoCase(const std::string &dir, const std::string &rel)
{
	std::string cur = dir;
	size_t start = 0;
	while(start <= rel.size()){
		size_t cut = rel.find_first_of("/\\", start);
		std::string part = rel.substr(start, cut == std::string::npos ? std::string::npos : cut - start);
		if(!part.empty()){
			std::string found = findNoCase(cur, part);
			if(found.empty())
				return std::string();
			cur = join(cur, found);
		}
		if(cut == std::string::npos)
			break;
		start = cut + 1;
	}
	return cur;
}

bool
readAll(const std::string &path, std::vector<uint8_t> &buf)
{
	FILE *f = open(path, "rb");
	if(f == nullptr)
		return false;
	int64_t n = size(path);
	if(n < 0){
		fclose(f);
		return false;
	}
	buf.resize((size_t)n);
	bool ok = n == 0 || fread(buf.data(), 1, (size_t)n, f) == (size_t)n;
	fclose(f);
	return ok;
}

bool
writeAll(const std::string &path, const uint8_t *data, size_t n)
{
	FILE *f = open(path, "wb");
	if(f == nullptr)
		return false;
	bool ok = n == 0 || fwrite(data, 1, n, f) == n;
	ok = fclose(f) == 0 && ok;
	return ok;
}

bool
writeAll(const std::string &path, const std::vector<uint8_t> &buf)
{
	return writeAll(path, buf.data(), buf.size());
}

bool
copy(const std::string &src, const std::string &dst, void (*onBytes)(void *, int64_t), void *user)
{
	FILE *in = open(src, "rb");
	if(in == nullptr)
		return false;
	FILE *out = open(dst, "wb");
	if(out == nullptr){
		fclose(in);
		return false;
	}
	std::vector<uint8_t> buf(1 << 20);
	bool ok = true;
	for(;;){
		size_t n = fread(buf.data(), 1, buf.size(), in);
		if(n == 0)
			break;
		if(fwrite(buf.data(), 1, n, out) != n){
			ok = false;
			break;
		}
		if(onBytes)
			onBytes(user, (int64_t)n);
	}
	if(ferror(in))
		ok = false;
	fclose(in);
	ok = fclose(out) == 0 && ok;
	return ok;
}

static std::string
norm(const std::string &p)
{
	std::string s = lower(p);
	for(auto &c : s)
		if(c == '\\')
			c = '/';
	while(s.size() > 1 && s[s.size()-1] == '/')
		s.erase(s.size()-1);
	return s;
}

bool
samePath(const std::string &a, const std::string &b)
{
	return norm(a) == norm(b);
}

bool
isInside(const std::string &child, const std::string &parent)
{
	std::string c = norm(child), p = norm(parent);
	return c.size() > p.size() && c.compare(0, p.size(), p) == 0 && c[p.size()] == '/';
}

bool
removeFile(const std::string &path)
{
#ifdef _WIN32
	return DeleteFileW(wide(path).c_str()) != 0;
#else
	return unlink(path.c_str()) == 0;
#endif
}

bool
removeTree(const std::string &dir)
{
	std::vector<Entry> entries;
	if(!list(dir, entries))
		return false;
	bool ok = true;
	for(const Entry &e : entries){
		std::string p = join(dir, e.name);
		ok = (e.isDir ? removeTree(p) : removeFile(p)) && ok;
	}
#ifdef _WIN32
	return RemoveDirectoryW(wide(dir).c_str()) != 0 && ok;
#else
	return rmdir(dir.c_str()) == 0 && ok;
#endif
}

}
