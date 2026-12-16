/* The INSANE FILIO service table (include/insane/file.h FilioCoreVtbl) and where zfilio.c keeps it. */
#ifndef INSANE_FILIO_H
#define INSANE_FILIO_H
typedef struct InsaneFilio {
    void* (*Open)(const char* name, const char* mode);
    void (*Close)(void* file);
    int (*Read)(void* file, void* buf, int size);
    int (*Write)(void* file, const void* buf, int size);
    int (*Tell)(void* file);
    void (*Seek)(void* file, int offset, int whence);
    void (*Flush)(void* file);
} InsaneFilio;
#ifndef INSANE_FILIO
#define INSANE_FILIO (*(InsaneFilio**)0x00708690)   /* g_zfilioFilio */
#endif
#endif
