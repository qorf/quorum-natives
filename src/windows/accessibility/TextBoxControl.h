#pragma once

#include <UIAutomation.h>
#include <string>

#include "jni.h"

#include "Resources.h"
#include "ControlT.h"
#include "TextControlBase.h"

class TextBoxProvider;

class TextBoxControl : public ControlT<TextBoxControl, TextBoxProvider, TextControlBase>
{
	public:
		TextBoxControl(JNIEnv* env, std::wstring&& controlName, std::wstring&& controlDescription, jobject jItem);

		bool IsBeginningOfToken(int index) override;
		int GetIndexOfLine(int line) override;
		int GetLineIndexOfCharacter(int characterIndex) override;
		std::wstring GetText() override;
		std::wstring GetText(int startIndex, int endIndex) override;
		int GetSize() override;
		Range GetSelectionRange() override;
		void Select(const Range& range) override;
		bool IsErrorAtIndex(int index) override;

		bool HasStructure() override;
		int GetStyleFlags(int index) override;
		int GetHeadingLevel(int index) override;
		std::wstring GetLanguage(int index) override;
		int GetBoundaryAfter(int index) override;
		int GetBoundaryBefore(int index) override;
		int IsBlockStart(int index) override;
		int IsLineStart(int index) override;
		Range GetLinkRange(int index) override;
		bool IsReadOnly() override;
		std::vector<UiaRect> GetRangeBounds(int start, int end) override;

	private:
		int CallIndexMethod(jmethodID method, int index, int fallback);
};
