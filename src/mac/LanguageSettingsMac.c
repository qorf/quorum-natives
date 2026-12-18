// LanguageSettingsMac.c: the person's languages on the Mac, most preferred
// first, from System Settings, General, Language and Region.
// Java's plugins.quorum.Libraries.Culture.Support.NativeLanguageSettings
// calls this. Java's own Locale reads only the first of these languages, so
// Quorum asks Core Foundation for the whole list. Plain C, so it is compiled
// without -fobjc-arc.

#include <jni.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdlib.h>

// Must match LANGUAGE_TAG_SEPARATOR in CultureSettings.quorum.
#define LANGUAGE_TAG_SEPARATOR CFSTR(",")

// Returns the language tags (such as fr-CA or zh-Hant-TW) joined by
// LANGUAGE_TAG_SEPARATOR, or an empty string when there are none.
JNIEXPORT jstring JNICALL Java_plugins_quorum_Libraries_Culture_Support_NativeLanguageSettings_GetPreferredLanguageTags(JNIEnv* env, jclass type) {
    CFArrayRef languages = CFLocaleCopyPreferredLanguages();
    if (languages == NULL) {
        return (*env)->NewStringUTF(env, "");
    }
    CFStringRef joined = CFStringCreateByCombiningStrings(kCFAllocatorDefault, languages, LANGUAGE_TAG_SEPARATOR);
    CFRelease(languages);
    if (joined == NULL) {
        return (*env)->NewStringUTF(env, "");
    }

    // Java strings are UTF-16, as CFString's characters are.
    CFIndex length = CFStringGetLength(joined);
    UniChar* characters = (UniChar*) malloc(length > 0 ? length * sizeof(UniChar) : sizeof(UniChar));
    if (characters == NULL) {
        CFRelease(joined);
        return (*env)->NewStringUTF(env, "");
    }
    CFStringGetCharacters(joined, CFRangeMake(0, length), characters);
    jstring result = (*env)->NewString(env, (const jchar*) characters, (jsize) length);
    free(characters);
    CFRelease(joined);
    return result;
}
