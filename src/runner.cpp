#include "runner.hpp"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <fcntl.h>
#include <poll.h>
#include <sys/mman.h>
#include <sys/wait.h>
#ifdef __APPLE__
#include <filesystem>
#include <string>
#include <sys/event.h>
#include <thread>
#else
#include <sys/prctl.h>
#endif
#include <system_error>
#include <unistd.h>

namespace {
using steady = std::chrono::steady_clock;

double seconds_since(steady::time_point start) {
  return std::chrono::duration<double>(steady::now() - start).count();
}

// Don't start another repeat after this long
constexpr double repeat_budget = 2;

// Sent to the parent when the view is prepared, and after each repeat
struct message {
  enum { prepared, rendered } type;
  double seconds, overhead;
};

// Stops this process if its parent is killed
void exit_with_parent([[maybe_unused]] pid_t parent) {
#ifdef __APPLE__
  const int queue = kqueue();
  struct kevent event;
  EV_SET(&event, parent, EVFILT_PROC, EV_ADD, NOTE_EXIT, 0, nullptr);
  if (queue < 0 || kevent(queue, &event, 1, nullptr, 0, nullptr))
    return;
  std::thread([queue] {
    struct kevent e;
    while (kevent(queue, nullptr, 0, &e, 1, nullptr) < 0 && errno == EINTR)
      ;
    kill(0, SIGKILL); // The process group, including any commands
  }).detach();
#else
  prctl(PR_SET_PDEATHSIG, SIGKILL);
#endif
}

#ifdef __APPLE__
// command.hpp can't create files in memory, and the child doesn't clean up. So
// give each child its own temporary directory, and delete it afterwards.
class temporary_directory {
public:
  temporary_directory()
      : path((std::filesystem::temp_directory_path() / "bench.XXXXXX")) {
    if (!mkdtemp(path.data()))
      throw std::system_error(errno, std::generic_category(), "mkdtemp");
  }
  ~temporary_directory() {
    std::error_code ignored;
    std::filesystem::remove_all(path, ignored);
  }
  temporary_directory(const temporary_directory &) = delete;
  temporary_directory &operator=(const temporary_directory &) = delete;

  void use() const { setenv("TMPDIR", path.c_str(), 1); }

private:
  std::string path;
};
#else
struct temporary_directory {
  void use() const {}
};
#endif

[[noreturn]] void child(const bench_variant &variant, const bench_view &view,
                        int repeats, std::span<float> image, int fd,
                        pid_t parent) {
  // The child leads its own process group, which is killed as a whole. This
  // includes any commands that it runs.
  setpgid(0, 0);
  exit_with_parent(parent);

  auto send = [&](const message &m) {
    if (write(fd, &m, sizeof m) != sizeof m)
      _exit(1);
  };

  void *state = variant.prepare(&view);
  if (!state)
    _exit(1);
  // Otherwise the first render has to wait for the memory
  std::ranges::fill(image, 0.0f);
  send({message::prepared, 0, 0});

  const auto first = steady::now();
  for (int i = 0; i < repeats; ++i) {
    if (i > 0 && seconds_since(first) >= repeat_budget)
      break;
    bench_timing timing{-1, 0};
    const auto start = steady::now();
    const int error = variant.render(state, image.data(), &timing);
    const double elapsed = seconds_since(start);
    if (error)
      _exit(1);
    const double total = timing.seconds >= 0 ? timing.seconds : elapsed;
    send({message::rendered, total - timing.overhead, timing.overhead});
  }
  // Skip destructors. Libraries often have threads that never finish.
  _exit(0);
}

// So that an interrupt also stops the child, which is in another group
volatile sig_atomic_t running_child = 0;

void on_interrupt(int signal) {
  if (running_child)
    kill(-running_child, SIGKILL);
  _exit(128 + signal);
}
} // namespace

shared_image::shared_image(std::size_t size) : size(size) {
  void *p = mmap(nullptr, size * sizeof(float), PROT_READ | PROT_WRITE,
                 MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  if (p == MAP_FAILED)
    throw std::system_error(errno, std::generic_category(), "mmap");
  data = static_cast<float *>(p);
}

shared_image::~shared_image() { munmap(data, size * sizeof(float)); }

run_result run(const bench_variant &variant, const bench_view &view,
               int repeats, double timeout, std::span<float> image) {
  run_result result;
  if (!variant.supports(&view)) {
    result.status = run_result::unsupported;
    return result;
  }

  int fds[2];
  if (pipe2(fds, O_CLOEXEC))
    throw std::system_error(errno, std::generic_category(), "pipe");
  std::signal(SIGINT, on_interrupt);
  std::signal(SIGTERM, on_interrupt);

  const temporary_directory temporary;
  const pid_t parent = getpid();
  const pid_t pid = fork();
  if (pid < 0)
    throw std::system_error(errno, std::generic_category(), "fork");
  if (pid == 0) {
    std::signal(SIGINT, SIG_DFL);
    std::signal(SIGTERM, SIG_DFL);
    close(fds[0]);
    temporary.use();
    child(variant, view, repeats, image, fds[1], parent);
  }
  setpgid(pid, pid); // Whichever process is first
  running_child = pid;
  close(fds[1]);

  // The timeout applies separately to the preparation, and to each repeat
  bool timed_out = false;
  auto start = steady::now();
  for (;;) {
    const double remaining = timeout - seconds_since(start);
    pollfd p{fds[0], POLLIN, 0};
    const int ready =
        remaining > 0 ? poll(&p, 1, int(remaining * 1000) + 1) : 0;
    if (ready < 0 && errno == EINTR)
      continue;
    if (ready <= 0) {
      timed_out = true;
      break;
    }
    message m;
    if (read(fds[0], &m, sizeof m) != sizeof m)
      break; // The child has finished
    start = steady::now();
    if (m.type == message::rendered) {
      if (result.repeats++ == 0 || m.seconds < result.seconds) {
        result.seconds = m.seconds;
        result.overhead = m.overhead;
      }
    }
  }

  kill(-pid, SIGKILL);
  close(fds[0]);
  int status = 0;
  while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
    ;
  running_child = 0;

  if (timed_out)
    result.status =
        result.repeats ? run_result::ok : run_result::timed_out;
  else if (WIFEXITED(status) || WTERMSIG(status) == SIGKILL)
    // Closing the pipe is the last thing it does, so we could have killed it
    result.status = result.repeats ? run_result::ok : run_result::failed;
  else
    result.status = run_result::crashed;
  return result;
}
