/* The parts of the INSANE services that the game's libjpeg uses (tables in include/insane/insane.h). */
#ifndef INSANE_JPEG_H
#define INSANE_JPEG_H
typedef struct InsaneFileService {
  void* (*Open) (const char* name, const char* mode);
  void (*Close) (void* file);
  int (*Read) (void* file, void* buf, int size);
} InsaneFileService;
typedef struct InsaneMemoryService {
  void* (*Alloc) (unsigned int size, const char* file, int line);
  void (*Free) (void* p, const char* file, int line);
} InsaneMemoryService;
#endif
