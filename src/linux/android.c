// Android: what the game asks the app for (tools/android/java/org/rs3d/game/GameActivity.java).
#ifdef __ANDROID__
#include <SDL3/SDL_system.h>
#include <jni.h>
#include <string.h>

#include "pc/option_pages.h"

static int s_result;

// text: the field's buffer (500 bytes, field.s), its new text on return if the player typed one.
void keyboard_AskField(char* text, int max, int passcode)
{
    s_result = 0;
    JNIEnv* env = SDL_GetAndroidJNIEnv();
    if (!env || (*env)->PushLocalFrame(env, 8) != 0)
        return;
    const jobject app = SDL_GetAndroidActivity();
    const jmethodID ask = app ? (*env)->GetMethodID(env, (*env)->GetObjectClass(env, app), "askText",
                                                    "(Ljava/lang/String;Ljava/lang/String;IZ)Ljava/lang/String;") : NULL;
    if (ask) {
        char old[64] = "";                 // the empty passcode box holds dashes
        for (size_t i = 0; !passcode && i < sizeof old - 1 && text[i]; i++)
            old[i] = text[i] >= ' ' && text[i] <= '~' ? text[i] : ' ';
        const jstring typed = (*env)->CallObjectMethod(env, app, ask, (*env)->NewStringUTF(env, passcode ? "Passcode" : "Pilot name"),
                                                       (*env)->NewStringUTF(env, old), (jint)max, (jboolean)(passcode != 0));
        const char* t = typed && !(*env)->ExceptionCheck(env) ? (*env)->GetStringUTFChars(env, typed, NULL) : NULL;
        s_result = 2;
        if (t) {
            if (*t && strlen(t) <= (size_t)max) {
                strcpy(text, t);
                s_result = 1;
            }
            (*env)->ReleaseStringUTFChars(env, typed, t);
        }
    }
    (*env)->ExceptionClear(env);
    (*env)->PopLocalFrame(env, NULL);
}

int keyboard_FieldResult(void) { return s_result; }
#endif
