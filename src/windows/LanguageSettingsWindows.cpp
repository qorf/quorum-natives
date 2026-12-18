// LanguageSettingsWindows.cpp: the person's languages on Windows, most
// preferred first, from Settings, Time and language, Language and region.
// Java's plugins.quorum.Libraries.Culture.Support.NativeLanguageSettings
// calls this. Java's own Locale reads only one language, so Quorum asks
// Windows for the whole list with GetUserPreferredUILanguages.

#include <jni.h>
#include <windows.h>
#include <vector>

// Must match LANGUAGE_TAG_SEPARATOR in CultureSettings.quorum.
static const wchar_t LANGUAGE_TAG_SEPARATOR = L',';

// Returns the language names (such as fr-CA) joined by
// LANGUAGE_TAG_SEPARATOR, or an empty string when there are none.
extern "C" JNIEXPORT jstring JNICALL Java_plugins_quorum_Libraries_Culture_Support_NativeLanguageSettings_GetPreferredLanguageTags(JNIEnv* env, jclass type) {
    ULONG count = 0;
    ULONG size = 0;
    if (!GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, NULL, &size) || size == 0) {
        return env->NewStringUTF("");
    }

    // The names come as one buffer: each name ends with a zero, and an extra
    // zero ends the list.
    std::vector<wchar_t> names(size);
    if (!GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, names.data(), &size)) {
        return env->NewStringUTF("");
    }

    std::vector<wchar_t> joined;
    ULONG index = 0;
    while (index < size && names[index] != L'\0') {
        if (!joined.empty()) {
            joined.push_back(LANGUAGE_TAG_SEPARATOR);
        }
        while (index < size && names[index] != L'\0') {
            joined.push_back(names[index]);
            index++;
        }
        index++;
    }

    // wchar_t is UTF-16 on Windows, as Java strings are.
    return env->NewString(reinterpret_cast<const jchar*>(joined.data()), static_cast<jsize>(joined.size()));
}
