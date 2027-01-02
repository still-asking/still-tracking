// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <spawn.h>
#include <sys/wait.h>

#include <array>
#include <csignal>
#include <stdexcept>
#include <string>

// another program, that runs until it is killed or until the end of this object
class StartedProgram {
 private:
  pid_t process_ = 0;

 public:
  StartedProgram(std::string path, std::string argument) {
    const std::array<char*, 3> arguments = {path.data(), argument.data(), nullptr};
    if (posix_spawn(&process_, path.c_str(), nullptr, nullptr, arguments.data(), nullptr) != 0) {
      throw std::runtime_error("program '" + path + "' did not start");
    }
  }
  StartedProgram(const StartedProgram&) = delete;
  StartedProgram& operator=(const StartedProgram&) = delete;
  StartedProgram(StartedProgram&&) = delete;
  StartedProgram& operator=(StartedProgram&&) = delete;
  ~StartedProgram() {
    kill();
  }

  // instantly, like a crash
  void kill() {
    if (process_ != 0) {
      ::kill(process_, SIGKILL);
      waitpid(process_, nullptr, 0);
      process_ = 0;
    }
  }
};
