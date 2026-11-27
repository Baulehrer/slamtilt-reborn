#pragma once
#include <filesystem>
#include <system_error>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif
namespace slam {
#ifndef _WIN32
namespace detail {
// Best effort: some filesystems refuse fsync on directory handles.
inline void sync_path(const std::filesystem::path &path, int flags) {
  const int fd = ::open(path.c_str(), flags);
  if (fd < 0)
    return;
  (void)::fsync(fd);
  (void)::close(fd);
}
} // namespace detail
#endif
// Replace an existing regular file without deleting it before the replacement.
// Contents are flushed before the rename, so a crash leaves either the old or
// the new file, never an empty one.
inline void atomic_replace_file(const std::filesystem::path &from,
                                const std::filesystem::path &to) {
#ifdef _WIN32
  if (!MoveFileExW(from.c_str(), to.c_str(),
                   MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    throw std::system_error(static_cast<int>(GetLastError()),
                            std::system_category(), "Replace file");
#else
  detail::sync_path(from, O_RDONLY);
  std::filesystem::rename(from, to);
  const auto dir = to.parent_path();
  detail::sync_path(dir.empty() ? std::filesystem::path(".") : dir,
                    O_RDONLY | O_DIRECTORY);
#endif
}
} // namespace slam
