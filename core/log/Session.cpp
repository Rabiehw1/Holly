/*
	Holly session files: the logs folder, holly.log and last-session.json

	Copyright 2026 Holly contributors

	This file is part of Holly.

	Holly is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 2 of the License, or
	(at your option) any later version.

	Holly is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with Holly.  If not, see <https://www.gnu.org/licenses/>.
 */
#include "Session.h"
#include "version.h"
#include <nowide/cstdio.hpp>
#include <nowide/cstdlib.hpp>
#include <cerrno>
#include <nowide/convert.hpp>
#include <cstring>
#include <ctime>
#include <exception>
#include <mutex>
#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#include <process.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace session
{

static std::string argConfigDir;
static std::string argLogsDir;
static std::string logsDir;
static std::string holly_log;
static std::string game;
static std::string started;
static std::string state;
static std::string detail;
static std::mutex lock;

static std::string withSlash(std::string dir)
{
	if (!dir.empty() && dir.back() != '/' && dir.back() != '\\')
#ifdef _WIN32
		dir += '\\';
#else
		dir += '/';
#endif
	return dir;
}

void parseArgs(int argc, const char * const argv[])
{
	for (int i = 1; i + 1 < argc; i++)
	{
		if (!strcmp(argv[i], "-config_path") || !strcmp(argv[i], "--config_path"))
			argConfigDir = withSlash(argv[++i]);
		else if (!strcmp(argv[i], "-logs_path") || !strcmp(argv[i], "--logs_path"))
			argLogsDir = withSlash(argv[++i]);
	}
}

const std::string& configDir() {
	return argConfigDir;
}

const std::string& logPath() {
	return holly_log;
}

static void makeDirs(const std::string& dir)
{
	// Create each missing level; existing ones fail harmlessly.
	for (size_t i = 1; i <= dir.size(); i++)
	{
		if (i == dir.size() || dir[i] == '/' || dir[i] == '\\')
		{
			std::string part = dir.substr(0, i);
#ifdef _WIN32
			if (part.size() == 2 && part[1] == ':')
				continue;
			std::wstring wide(part.size() + 1, L'\0');
			int n = MultiByteToWideChar(CP_UTF8, 0, part.c_str(), -1, &wide[0], (int)wide.size());
			if (n > 0)
				_wmkdir(wide.c_str());
#else
			::mkdir(part.c_str(), 0755);
#endif
		}
	}
}

static std::string now()
{
	time_t t = time(nullptr);
	struct tm tm;
#ifdef _WIN32
	gmtime_s(&tm, &t);
#else
	gmtime_r(&t, &tm);
#endif
	char buf[32];
	strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tm);
	return buf;
}

static std::string jsonString(const std::string& s)
{
	std::string out = "\"";
	for (unsigned char c : s)
	{
		switch (c)
		{
		case '"': out += "\\\""; break;
		case '\\': out += "\\\\"; break;
		case '\n': out += "\\n"; break;
		case '\r': out += "\\r"; break;
		case '\t': out += "\\t"; break;
		default:
			if (c < 0x20) {
				char buf[8];
				snprintf(buf, sizeof(buf), "\\u%04x", c);
				out += buf;
			}
			else
				out += (char)c;
		}
	}
	return out + "\"";
}

static int processId()
{
#ifdef _WIN32
	return _getpid();
#else
	return getpid();
#endif
}

// The caller holds lock. Never remove the last known good status first.
static bool replaceFile(const std::string& path, const std::string& body)
{
	static unsigned serial = 0;
	std::string tmp;
	FILE *f = nullptr;
	for (int attempt = 0; attempt < 32; ++attempt)
	{
		tmp = path + "." + std::to_string(processId()) + "." + std::to_string(++serial) + ".tmp";
		f = nowide::fopen(tmp.c_str(), "wbx");
		if (f != nullptr || errno != EEXIST)
			break;
	}
	if (f == nullptr)
		return false;
	bool ok = fwrite(body.data(), 1, body.size(), f) == body.size() && fflush(f) == 0;
	if (fclose(f) != 0)
		ok = false;
#ifdef _WIN32
	if (ok)
		ok = MoveFileExW(nowide::widen(tmp).c_str(), nowide::widen(path).c_str(),
				MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
	if (ok)
		ok = nowide::rename(tmp.c_str(), path.c_str()) == 0;
#endif
	if (!ok)
		nowide::remove(tmp.c_str());
	return ok;
}

static void snapshotStatus()
{
	FILE *f = nowide::fopen((logsDir + "last-session.json").c_str(), "rb");
	if (f == nullptr)
		return;
	std::string body;
	char buf[4096];
	while (body.size() < 1024 * 1024)
	{
		size_t n = fread(buf, 1, sizeof(buf), f);
		body.append(buf, n);
		if (n < sizeof(buf))
			break;
	}
	bool complete = feof(f) && !ferror(f);
	if (fclose(f) == 0 && complete && !body.empty())
		replaceFile(logsDir + "last-session.prev.json", body);
}

static void writeStatus(const std::string& ended)
{
	if (logsDir.empty())
		return;
	std::string body = "{\n"
		"  \"schema\": 1,\n"
		"  \"version\": " + jsonString(GIT_VERSION) + ",\n"
		"  \"commit\": " + jsonString(GIT_HASH) + ",\n"
		"  \"pid\": " + std::to_string(processId()) + ",\n"
		"  \"started\": " + jsonString(started) + ",\n"
		"  \"ended\": " + (ended.empty() ? std::string("null") : jsonString(ended)) + ",\n"
		"  \"state\": " + jsonString(state) + ",\n"
		"  \"detail\": " + jsonString(detail) + ",\n"
		"  \"game\": " + jsonString(game) + ",\n"
		"  \"log\": \"holly.log\"\n"
		"}\n";
	replaceFile(logsDir + "last-session.json", body);
}

static void rotate(const char *name, const char *prevName)
{
	std::string from = logsDir + name;
	std::string to = logsDir + prevName;
	nowide::remove(to.c_str());
	nowide::rename(from.c_str(), to.c_str());
}

#ifdef _WIN32
static LPTOP_LEVEL_EXCEPTION_FILTER previousFilter;

static LONG WINAPI crashFilter(EXCEPTION_POINTERS *info)
{
	char buf[96];
	snprintf(buf, sizeof(buf), "exception %08lx at %p",
			info->ExceptionRecord->ExceptionCode, info->ExceptionRecord->ExceptionAddress);
	fail("crashed", buf);
	return previousFilter != nullptr ? previousFilter(info) : EXCEPTION_CONTINUE_SEARCH;
}
#endif

static std::terminate_handler previousTerminate;

static void onTerminate()
{
	fail("crashed", "unhandled C++ exception");
	if (previousTerminate != nullptr)
		previousTerminate();
	abort();
}

void start(const std::string& defaultConfigDir)
{
	std::lock_guard<std::mutex> _(lock);
	if (!logsDir.empty())
		return;
	const char *env = nowide::getenv("HOLLY_LOGS");
	if (!argLogsDir.empty())
		logsDir = argLogsDir;
	else if (env != nullptr && env[0] != '\0')
		logsDir = withSlash(env);
	else
		logsDir = withSlash(argConfigDir.empty() ? defaultConfigDir : argConfigDir) + "logs" +
#ifdef _WIN32
			"\\";
#else
			"/";
#endif
	if (!argConfigDir.empty())
		makeDirs(argConfigDir + "data");
	makeDirs(logsDir);
	rotate("holly.log", "holly.prev.log");
	snapshotStatus();
	holly_log = logsDir + "holly.log";
	started = now();
	state = "running";
	writeStatus("");
#ifdef _WIN32
	previousFilter = SetUnhandledExceptionFilter(crashFilter);
#endif
	previousTerminate = std::set_terminate(onTerminate);
}

void setGame(const std::string& path)
{
	std::lock_guard<std::mutex> _(lock);
	game = path;
	if (state == "running")
		writeStatus("");
}

void finish()
{
	std::lock_guard<std::mutex> _(lock);
	if (state != "running")
		return;
	state = "exited";
	writeStatus(now());
}

void fail(const char *newState, const std::string& newDetail)
{
	// May run inside a crash handler: don't wait forever on the lock.
	std::unique_lock<std::mutex> lk(lock, std::try_to_lock);
	if (!lk.owns_lock() || state != "running")
		return;
	state = newState;
	detail = newDetail;
	writeStatus(now());
}

}
