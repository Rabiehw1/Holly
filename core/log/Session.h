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
#pragma once
#include <string>

/*
 * The launcher conventions Holly shares with Coppermine (see README.md,
 * "Launching, logs and releases"):
 *
 *   holly.exe [-config_path <folder>] [-logs_path <folder>] [<game image>]
 *
 * -config_path  folder for holly.cfg and the data\ folder (default: next to
 *               holly.exe, as before)
 * -logs_path    folder for the logs (default: <config folder>\logs). The
 *               HOLLY_LOGS environment variable does the same.
 *
 * Files in the logs folder:
 *   holly.log               everything Holly logs, always written
 *   last-session.json       how the current or most recent run went
 * The previous run's files are kept as holly.prev.log and
 * last-session.prev.json.
 */
namespace session
{

// First thing in main(): reads -config_path and -logs_path. Does not touch
// any file yet.
void parseArgs(int argc, const char * const argv[]);

// The folder given with -config_path, with a trailing separator, or empty.
const std::string& configDir();

// After the config folder is known: rotates the previous run's files,
// marks the session as running and installs the crash handler.
// defaultConfigDir is used when -config_path wasn't given.
void start(const std::string& defaultConfigDir);

// Full path of holly.log, or empty before start().
const std::string& logPath();

// Records the game being run (shown in last-session.json).
void setGame(const std::string& path);

// The run ended normally.
void finish();

// The run is ending because of an error; detail is a short description.
void fail(const char *state, const std::string& detail);

}
