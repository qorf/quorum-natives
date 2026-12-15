#include <iostream>
#include <string>
#include <strsafe.h>

#include "TextBoxControl.h"
#include "TextBoxProvider.h"
#include "ControlTImpl.h"

TextBoxControl::TextBoxControl(JNIEnv* env, std::wstring&& name, std::wstring&& description, jobject jItem) : ControlT(env, std::move(name), std::move(description), jItem)
{
}

std::wstring TextBoxControl::GetText()
{
	JNIEnv* env = GetJNIEnv();
	if (env != NULL && javaItem != nullptr)
	{
		jstring jText = reinterpret_cast<jstring>(env->CallObjectMethod(javaItem, JavaClass_TextBox.GetText));

		const char* nativeText = env->GetStringUTFChars(jText, 0);
		std::wstring wText = CreateWideStringFromUTF8Win32(nativeText);

		env->ReleaseStringUTFChars(jText, nativeText);

		return wText;
	}

	return L"";
}

std::wstring TextBoxControl::GetText(int startIndex, int endIndex)
{
	JNIEnv* env = GetJNIEnv();
	if (env != NULL && javaItem != nullptr)
	{
		jstring jText = reinterpret_cast<jstring>(env->CallObjectMethod(javaItem, JavaClass_TextBox.GetPartialText, startIndex, endIndex));

		const char* nativeText = env->GetStringUTFChars(jText, 0);
		std::wstring wText = CreateWideStringFromUTF8Win32(nativeText);

		env->ReleaseStringUTFChars(jText, nativeText);

		return wText;
	}

	return L"";
}

int TextBoxControl::GetSize()
{
	JNIEnv* env = GetJNIEnv();

	jint size = 0;
	if (env != NULL && javaItem != nullptr)
	{
		size = env->CallIntMethod(javaItem, JavaClass_TextBox.GetSize);
	}

	return static_cast<int>(size);
}

int TextBoxControl::GetIndexOfLine(int line)
{
	JNIEnv* env = GetJNIEnv();

	jint index = 0;
	if (env != NULL && javaItem != nullptr)
	{
		index = env->CallIntMethod(javaItem, JavaClass_TextBox.GetIndexOfLine, (jint)line);
	}
	return (int)index;
}

bool TextBoxControl::IsBeginningOfToken(int index)
{
	JNIEnv* env = GetJNIEnv();
	if (env != NULL && javaItem != nullptr)
	{
		if (env->CallBooleanMethod(javaItem, JavaClass_TextBox.IsBeginningOfToken, index))
		{
			return true;
		}
	}

	return false;
}

int TextBoxControl::GetLineIndexOfCharacter(int characterIndex)
{
	JNIEnv* env = GetJNIEnv();

	jint lineIndex = 0;
	if (env != NULL && javaItem != nullptr)
	{
		lineIndex = env->CallIntMethod(javaItem, JavaClass_TextBox.GetLineIndexOfCharacter, characterIndex);
	}
	return lineIndex;
}

Range TextBoxControl::GetSelectionRange()
{
	JNIEnv* env = GetJNIEnv();
	Range selectionRange = { {0}, {0} };
	if (env != NULL && javaItem != nullptr)
	{
		jint index = 0;
		jobject JO_selection;
		
		JO_selection = env->CallObjectMethod(javaItem, JavaClass_TextBox.GetSelection);

		index = env->CallIntMethod(JO_selection, JavaClass_TextBoxSelection.GetStartIndex);
		selectionRange.begin = (int)index;

		index = env->CallIntMethod(JO_selection, JavaClass_TextBoxSelection.GetEndIndex);
		selectionRange.end = (int)index;
	}

	return selectionRange;
}

void TextBoxControl::Select(const Range& range)
{
	JNIEnv* env = GetJNIEnv();
	if (env != NULL && javaItem != nullptr)
	{
		env->CallVoidMethod(javaItem, JavaClass_TextBox.Select, range.begin, range.end);
	}
}

bool TextBoxControl::IsErrorAtIndex(int index)
{
	JNIEnv* env = GetJNIEnv();
	if (env != NULL && javaItem != nullptr)
	{
		if (env->CallStaticBooleanMethod(JavaClass_AccessibilityManager.me, JavaClass_AccessibilityManager.IsErrorAtIndex, javaItem, index))
		{
			return true;
		}
	}

	return false;
}

// =========== Rich text structure, asked of Java on demand, as the text is.

// Calls a static AccessibilityManager method that takes the TextBox and an
// index and returns an integer. Gives the fallback when Java can't be asked.
int TextBoxControl::CallIndexMethod(jmethodID method, int index, int fallback)
{
	JNIEnv* env = GetJNIEnv();
	if (env == NULL || javaItem == nullptr || method == nullptr)
	{
		return fallback;
	}
	jint result = env->CallStaticIntMethod(JavaClass_AccessibilityManager.me, method, javaItem, (jint)index);
	if (env->ExceptionCheck())
	{
		env->ExceptionClear();
		return fallback;
	}
	return (int)result;
}

bool TextBoxControl::HasStructure()
{
	JNIEnv* env = GetJNIEnv();
	if (env == NULL || javaItem == nullptr || JavaClass_AccessibilityManager.HasTextBoxStructure == nullptr)
	{
		return false;
	}
	jboolean result = env->CallStaticBooleanMethod(JavaClass_AccessibilityManager.me, JavaClass_AccessibilityManager.HasTextBoxStructure, javaItem);
	if (env->ExceptionCheck())
	{
		env->ExceptionClear();
		return false;
	}
	return result == JNI_TRUE;
}

int TextBoxControl::GetStyleFlags(int index)
{
	return CallIndexMethod(JavaClass_AccessibilityManager.GetTextBoxStyleFlags, index, 0);
}

int TextBoxControl::GetHeadingLevel(int index)
{
	return CallIndexMethod(JavaClass_AccessibilityManager.GetTextBoxHeadingLevel, index, 0);
}

int TextBoxControl::GetBoundaryAfter(int index)
{
	return CallIndexMethod(JavaClass_AccessibilityManager.GetTextBoxBoundaryAfter, index, -1);
}

int TextBoxControl::GetBoundaryBefore(int index)
{
	return CallIndexMethod(JavaClass_AccessibilityManager.GetTextBoxBoundaryBefore, index, -1);
}

int TextBoxControl::IsBlockStart(int index)
{
	return CallIndexMethod(JavaClass_AccessibilityManager.IsTextBoxBlockStart, index, -1);
}

int TextBoxControl::IsLineStart(int index)
{
	return CallIndexMethod(JavaClass_AccessibilityManager.IsTextBoxLineStart, index, -1);
}

std::wstring TextBoxControl::GetLanguage(int index)
{
	JNIEnv* env = GetJNIEnv();
	if (env == NULL || javaItem == nullptr || JavaClass_AccessibilityManager.GetTextBoxLanguage == nullptr)
	{
		return L"";
	}
	jstring jText = reinterpret_cast<jstring>(env->CallStaticObjectMethod(JavaClass_AccessibilityManager.me, JavaClass_AccessibilityManager.GetTextBoxLanguage, javaItem, (jint)index));
	if (env->ExceptionCheck())
	{
		env->ExceptionClear();
		return L"";
	}
	if (jText == nullptr)
	{
		return L"";
	}
	const char* nativeText = env->GetStringUTFChars(jText, 0);
	WCHAR* wide = CreateWideStringFromUTF8Win32(nativeText);
	std::wstring result = (wide != nullptr) ? std::wstring(wide) : std::wstring(L"");
	delete[] wide;
	env->ReleaseStringUTFChars(jText, nativeText);
	env->DeleteLocalRef(jText);
	return result;
}

Range TextBoxControl::GetLinkRange(int index)
{
	Range none(-1, -1);
	JNIEnv* env = GetJNIEnv();
	if (env == NULL || javaItem == nullptr || JavaClass_AccessibilityManager.GetTextBoxLinkRange == nullptr)
	{
		return none;
	}
	jintArray values = (jintArray)env->CallStaticObjectMethod(JavaClass_AccessibilityManager.me, JavaClass_AccessibilityManager.GetTextBoxLinkRange, javaItem, (jint)index);
	if (env->ExceptionCheck())
	{
		env->ExceptionClear();
		return none;
	}
	if (values == nullptr)
	{
		return none;
	}
	Range result = none;
	if (env->GetArrayLength(values) >= 2)
	{
		jint ends[2];
		env->GetIntArrayRegion(values, 0, 2, ends);
		result = Range((int)ends[0], (int)ends[1]);
	}
	env->DeleteLocalRef(values);
	return result;
}

bool TextBoxControl::IsReadOnly()
{
	JNIEnv* env = GetJNIEnv();
	if (env == NULL || javaItem == nullptr || JavaClass_AccessibilityManager.IsTextBoxReadOnly == nullptr)
	{
		return false;
	}
	jboolean result = env->CallStaticBooleanMethod(JavaClass_AccessibilityManager.me, JavaClass_AccessibilityManager.IsTextBoxReadOnly, javaItem);
	if (env->ExceptionCheck())
	{
		env->ExceptionClear();
		return false;
	}
	return result == JNI_TRUE;
}

// The Java side gives four numbers per drawn line: left, top, width and
// height in screen pixels, as GetBoundingRectangle does for a whole item.
std::vector<UiaRect> TextBoxControl::GetRangeBounds(int start, int end)
{
	std::vector<UiaRect> rectangles;
	JNIEnv* env = GetJNIEnv();
	if (env == NULL || javaItem == nullptr || JavaClass_AccessibilityManager.GetTextBoxRangeBounds == nullptr)
	{
		return rectangles;
	}
	jdoubleArray values = (jdoubleArray)env->CallStaticObjectMethod(JavaClass_AccessibilityManager.me, JavaClass_AccessibilityManager.GetTextBoxRangeBounds, javaItem, (jint)start, (jint)end);
	if (env->ExceptionCheck())
	{
		env->ExceptionClear();
		return rectangles;
	}
	if (values == nullptr)
	{
		return rectangles;
	}
	jsize count = env->GetArrayLength(values) / 4;
	if (count > 0)
	{
		jdouble* numbers = env->GetDoubleArrayElements(values, 0);
		if (numbers != nullptr)
		{
			for (jsize i = 0; i < count; i++)
			{
				UiaRect rectangle = { numbers[i * 4], numbers[i * 4 + 1], numbers[i * 4 + 2], numbers[i * 4 + 3] };
				rectangles.push_back(rectangle);
			}
			env->ReleaseDoubleArrayElements(values, numbers, JNI_ABORT);
		}
	}
	env->DeleteLocalRef(values);
	return rectangles;
}

// Generate ControlT's members here, so other files can link to them.
template class ControlT<TextBoxControl, TextBoxProvider, TextControlBase>;
