#ifndef __ANDROID_DLEXT_H__
#define __ANDROID_DLEXT_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#ifndef __BEGIN_DECLS
#ifdef __cplusplus
#define __BEGIN_DECLS extern "C" {
#define __END_DECLS }
#else
#define __BEGIN_DECLS
#define __END_DECLS
#endif
#endif

#ifndef __INTRODUCED_IN
#define __INTRODUCED_IN(...)
#endif

#ifdef __APPLE__
typedef off_t off64_t;
#endif

__BEGIN_DECLS

enum {
  ANDROID_DLEXT_RESERVED_ADDRESS           = 0x1,
  ANDROID_DLEXT_RESERVED_ADDRESS_HINT      = 0x2,
  ANDROID_DLEXT_WRITE_RELRO                = 0x4,
  ANDROID_DLEXT_USE_RELRO                  = 0x8,
  ANDROID_DLEXT_USE_LIBRARY_FD             = 0x10,
  ANDROID_DLEXT_USE_LIBRARY_FD_OFFSET      = 0x20,
  ANDROID_DLEXT_FORCE_LOAD                 = 0x40,
  ANDROID_DLEXT_USE_NAMESPACE              = 0x200,
  ANDROID_DLEXT_RESERVED_ADDRESS_RECURSIVE = 0x400,
  ANDROID_DLEXT_MCPELAUNCHER_HOOKS         = 0x800000,

  ANDROID_DLEXT_VALID_FLAG_BITS = ANDROID_DLEXT_RESERVED_ADDRESS |
                                  ANDROID_DLEXT_RESERVED_ADDRESS_HINT |
                                  ANDROID_DLEXT_WRITE_RELRO |
                                  ANDROID_DLEXT_USE_RELRO |
                                  ANDROID_DLEXT_USE_LIBRARY_FD |
                                  ANDROID_DLEXT_USE_LIBRARY_FD_OFFSET |
                                  ANDROID_DLEXT_FORCE_LOAD |
                                  ANDROID_DLEXT_USE_NAMESPACE |
                                  ANDROID_DLEXT_RESERVED_ADDRESS_RECURSIVE |
                                  ANDROID_DLEXT_MCPELAUNCHER_HOOKS,
};

struct android_namespace_t;
struct mcpelauncher_hook_t {
  const char* name;
  void* value;
};

typedef struct {
  uint64_t flags;
  void* reserved_addr;
  size_t reserved_size;
  int relro_fd;
  int library_fd;
  off64_t library_fd_offset;
  struct android_namespace_t* library_namespace;
  struct mcpelauncher_hook_t* mcpelauncher_hooks;
} android_dlextinfo;

void* android_dlopen_ext(const char* __filename, int __flags, const android_dlextinfo* __info)
  __INTRODUCED_IN(21);

__END_DECLS

#endif
