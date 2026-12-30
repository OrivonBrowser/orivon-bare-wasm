// std::filesystem, which the C++ library was built with: what each kind of file is, listed and asked for.
// covers: f:bind
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <thread>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

namespace fs = std::filesystem;

static const char *kind(fs::file_status s)
{
	switch (s.type()) {
	case fs::file_type::regular: return "regular";
	case fs::file_type::directory: return "directory";
	case fs::file_type::symlink: return "symlink";
	case fs::file_type::block: return "block";
	case fs::file_type::character: return "character";
	case fs::file_type::fifo: return "fifo";
	case fs::file_type::socket: return "socket";
	case fs::file_type::not_found: return "not found";
	default: return "unknown";
	}
}

int main()
{
	fs::path dir = "/tmp/cxxfs";
	std::error_code ec;
	fs::remove_all(dir, ec);
	fs::create_directories(dir / "sub/deeper");
	std::ofstream(dir / "file") << "hello";
	mkfifo((dir / "fifo").c_str(), 0600);
	symlink("file", (dir / "link").c_str());
	int s = socket(AF_UNIX, SOCK_STREAM, 0);
	sockaddr_un a = {};
	a.sun_family = AF_UNIX;
	std::snprintf(a.sun_path, sizeof a.sun_path, "%s", (dir / "socket").c_str());
	std::printf("bind %d\n", bind(s, (sockaddr *)&a, sizeof a));

	std::map<std::string, std::string> seen;
	for (auto &entry : fs::directory_iterator(dir)) {
		auto sym = entry.symlink_status();
		seen[entry.path().filename()] = std::string(kind(sym)) + " followed " + kind(entry.status()) +
			(entry.is_fifo() ? " is_fifo" : "") + (entry.is_socket() ? " is_socket" : "") + (entry.is_directory() ? " is_directory" : "");
	}
	for (auto &[name, what] : seen) std::printf("%s: %s\n", name.c_str(), what.c_str());
	for (const char *path : {"/dev/null", "/tmp/cxxfs/fifo", "/tmp/cxxfs/nothing"}) std::printf("%s: %s\n", path, kind(fs::status(path, ec)));

	int deep = 0;
	for (auto &entry : fs::recursive_directory_iterator(dir)) deep += entry.is_directory();
	std::printf("folders %d\n", deep);
	fs::copy(dir / "file", dir / "copy");
	std::printf("size %ju perms %d\n", (uintmax_t)fs::file_size(dir / "copy"), (fs::status(dir / "copy").permissions() & fs::perms::owner_write) != fs::perms::none);
	fs::permissions(dir / "copy", fs::perms::owner_read, fs::perm_options::replace);
	std::printf("read only %o\n", (unsigned)(fs::status(dir / "copy").permissions()));
	std::printf("space %d\n", fs::space(dir, ec).capacity > 0);
	std::printf("processors %d\n", std::thread::hardware_concurrency() > 0);
	std::printf("removed %ju\n", (uintmax_t)fs::remove_all(dir));
	return 0;
}
