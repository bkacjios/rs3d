/*
 * s30-keyboard.h: the PocketGo S30's on-screen keyboard, for apps.
 *
 * s30-display draws it over the app that holds the display and reads the
 * gamepad for it; the app is frozen until the player is done, so this is one
 * blocking call. No library needed: include this file and call s30_keyboard().
 */
#ifndef S30_KEYBOARD_H
#define S30_KEYBOARD_H

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

enum { S30_KB_UNAVAILABLE = -1, S30_KB_CANCEL = 0, S30_KB_OK = 1 };

/*
 * Ask for a text of `min` to `max` characters (63 at most). `text` (`max` + 1
 * bytes at least) holds the text to start with, and the new one on
 * S30_KB_OK; else it is unchanged. `caps`: only A-Z and space. Printable
 * ASCII only. S30_KB_UNAVAILABLE: no s30-display, or an older one, or this
 * process does not hold the display.
 */
static inline int s30_keyboard(const char* title, char* text, int min, int max, int caps) {
	struct sockaddr_un addr = { .sun_family = AF_UNIX };
	char msg[256];
	ssize_t n = -1;
	int len, s = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0);

	if (s < 0) {
		return S30_KB_UNAVAILABLE;
	}
	strcpy(addr.sun_path, "/run/s30-display.sock");
	len = snprintf(msg, sizeof(msg), "keyboard %d %d %s\n%.35s\n%.63s", min, max, caps ? "caps" : "any", title, text);
	if (connect(s, (struct sockaddr*)&addr, sizeof(addr)) == 0 && send(s, msg, (size_t)len, MSG_NOSIGNAL) == len) {
		do {
			n = recv(s, msg, sizeof(msg) - 1, 0);
		} while (n < 0 && errno == EINTR);
	}
	close(s);
	if (n <= 0) {
		return S30_KB_UNAVAILABLE;
	}
	msg[n] = '\0';
	if (strncmp(msg, "ok\n", 3) == 0 && (int)strlen(msg + 3) <= max) {
		strcpy(text, msg + 3);
		return S30_KB_OK;
	}
	return strcmp(msg, "cancel") == 0 ? S30_KB_CANCEL : S30_KB_UNAVAILABLE;
}

#endif
