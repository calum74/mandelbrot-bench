/*
  Helpers for libraries that can only be used by running a command.

  If the command reports how long it took to render, then use that. Otherwise,
  render() should report the total time together with the overhead of starting
  the process and writing the image. Measure this in prepare(), by rendering a
  trivial view at the same resolution:

    // prepare()
    s->overhead = bench::measure_overhead(arguments(trivial_view, file));

    // render()
    auto r = bench::run_command(arguments(view, file));
    timing->seconds = r.seconds;
    timing->overhead = s->overhead;
    return !r.ok;

  There's no need for a timeout, because the driver kills the command as well.
*/
#pragma once

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <fcntl.h>
#include <spawn.h>
#include <stdexcept>
#include <string>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

extern "C" char **environ;

namespace bench {

// A file for the command to write to. On Linux it's in memory, so that the speed
// of the disk doesn't matter, and it's never left behind. On macOS it's in a
// temporary directory, which the driver deletes.
class memory_file {
public:
#ifdef __APPLE__
  memory_file() {
    const char *dir = std::getenv("TMPDIR");
    name = std::string(dir ? dir : "/tmp") + "/file.XXXXXX";
    fd = mkostemp(name.data(), O_CLOEXEC);
    if (fd < 0)
      throw std::runtime_error("cannot create a temporary file");
  }
  ~memory_file() {
    close(fd);
    unlink(name.c_str());
  }
  std::string path() const { return name; }
#else
  memory_file() : fd(memfd_create("bench", 0)) {
    if (fd < 0)
      throw std::runtime_error("cannot create a file in memory");
  }
  ~memory_file() { close(fd); }
  std::string path() const {
    return "/proc/" + std::to_string(getpid()) + "/fd/" + std::to_string(fd);
  }
#endif
  memory_file(const memory_file &) = delete;
  memory_file &operator=(const memory_file &) = delete;

  std::string read() const {
    std::string result;
    char buffer[1 << 16];
    for (ssize_t n; (n = pread(fd, buffer, sizeof buffer,
                               off_t(result.size()))) > 0;)
      result.append(buffer, std::size_t(n));
    return result;
  }

private:
  int fd;
#ifdef __APPLE__
  std::string name;
#endif
};

struct command_result {
  bool ok = false; // Whether it ran, and returned 0
  double seconds = 0;
  std::string output; // Its standard output
};

// Runs a command, which is looked up in PATH, and waits for it.
inline command_result run_command(const std::vector<std::string> &arguments) {
  std::vector<char *> argv;
  for (auto &a : arguments)
    argv.push_back(const_cast<char *>(a.c_str()));
  argv.push_back(nullptr);

  command_result result;
  int fds[2];
  if (pipe2(fds, O_CLOEXEC))
    return result;
  posix_spawn_file_actions_t actions;
  posix_spawn_file_actions_init(&actions);
  posix_spawn_file_actions_adddup2(&actions, fds[1], STDOUT_FILENO);

  const auto start = std::chrono::steady_clock::now();
  pid_t pid;
  const int error =
      posix_spawnp(&pid, argv[0], &actions, nullptr, argv.data(), environ);
  posix_spawn_file_actions_destroy(&actions);
  close(fds[1]);

  if (!error) {
    char buffer[4096];
    for (ssize_t n; (n = read(fds[0], buffer, sizeof buffer)) != 0;) {
      if (n > 0)
        result.output.append(buffer, std::size_t(n));
      else if (errno != EINTR)
        break;
    }
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
      ;
    result.ok = WIFEXITED(status) && WEXITSTATUS(status) == 0;
  }
  result.seconds = std::chrono::duration<double>(
                       std::chrono::steady_clock::now() - start)
                       .count();
  close(fds[0]);
  return result;
}

// Returns the fastest of a few attempts, or a negative number on failure
inline double measure_overhead(const std::vector<std::string> &arguments,
                               int repeats = 3) {
  double best = -1;
  for (int i = 0; i < repeats; ++i) {
    const auto r = run_command(arguments);
    if (!r.ok)
      return -1;
    best = best < 0 ? r.seconds : std::min(best, r.seconds);
  }
  return best;
}

} // namespace bench
