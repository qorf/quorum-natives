#pragma once

#include <UIAutomation.h>
#include <string>
#include <vector>

#include "jni.h"

#include "Resources.h"
#include "Item.h"

/* This structure stores the range that the caret encompasses in the text.
*  If the caret doesn't have a range, meaning it is only an insertion point for text,
*  then for the purposes of accessibility this is called the degenerate text range.
*  A degenerate text range is a range the begins and ends at the same EndPoint.
*/
struct Range
{
	Range() {};
	Range(int b, int e) : begin(b), end(e) {};
	int begin;
	int end;
};

/* CompareEndpointPair: Compares two Endpoints to determine whether or not one is less than, equal to, or greater than another.
*						  This function is used in several locations for walking the text line to determine various qualities about it.
*						  Less Than: To be less than an EndPoint means that a given EndPoint's line or character value is less than that of another.
*						  Greater than: To be greater than an EndPoint means that a given EndPoint's line or character value exceeds that of another.
*						  Equal To: To be equal to an EndPoint means that for a given EndPoint both its line and character values equal that of another.
*		Return: an Integer value that indicates where one EndPoint is in relation to another.
*/
inline int CompareEndpointPair(_In_ int endpoint1, _In_ int endpoint2)
{
	// Since the EndPoint will always reside on line zero we only need to compare whether the lefthand
	// EndPoint's character position is to the left, right, or same as the righthand side.
	if (endpoint1 < endpoint2)
	{
		// Lefthand EndPoint character position is to the left of the righthand side.
		return -1;
	}
	else if (endpoint1 > endpoint2)
	{
		// Lefthand EndPoint character position is to the right of the righthand side.
		return 1;
	}
	else
	{
		// The EndPoint's are equal to one another, return 0 to indicate this.
		return 0;
	}
}

/* The styles and block kinds a character of rich text can have, as bits.
*  AccessibilityManager.java's GetTextBoxStyleFlags gives them, from the
*  TextBox's accessible structure; keep the two lists the same.
*/
enum TextStyleFlags
{
	TextStyle_Strong = 1,
	TextStyle_Emphasis = 2,
	TextStyle_Underline = 4,
	TextStyle_StrikeThrough = 8,
	TextStyle_Superscript = 16,
	TextStyle_Subscript = 32,
	TextStyle_Code = 64,
	TextStyle_Link = 128,
	TextStyle_Quote = 256,
	TextStyle_CodeBlock = 512,
	TextStyle_ListItem = 1024,
	TextStyle_OrderedListItem = 2048,
	TextStyle_Picture = 4096,
	TextStyle_HeaderCell = 8192
};

class TextControlBase : public Item
{
public:
	TextControlBase(JNIEnv* env, std::wstring&& controlName, std::wstring&& controlDescription, jobject jItem);

	virtual bool IsBeginningOfToken(int index) = 0;
	virtual int GetIndexOfLine(int line) = 0;
	virtual int GetLineIndexOfCharacter(int characterIndex) = 0;
	virtual std::wstring GetText() = 0;
	virtual std::wstring GetText(int startIndex, int endIndex) = 0;
	virtual int GetSize() = 0;
	virtual Range GetSelectionRange() = 0;
	virtual void Select(const Range& range) = 0;
	virtual bool IsErrorAtIndex(int index) = 0;

	/* Rich text structure. A text control with no structure, such as a
	*  TextField or a plain TextBox, keeps these defaults: no styles, no
	*  boundaries (-1), and no block starts known (-1), so the range
	*  provider treats it as plain text, as before.
	*/
	virtual bool HasStructure() { return false; }
	virtual int GetStyleFlags(int index) { UNREFERENCED_PARAMETER(index); return 0; }
	virtual int GetHeadingLevel(int index) { UNREFERENCED_PARAMETER(index); return 0; }
	virtual std::wstring GetLanguage(int index) { UNREFERENCED_PARAMETER(index); return L""; }
	virtual int GetBoundaryAfter(int index) { UNREFERENCED_PARAMETER(index); return -1; }
	virtual int GetBoundaryBefore(int index) { UNREFERENCED_PARAMETER(index); return -1; }
	// 1 if a block (heading, paragraph, list item...) starts at the index,
	// 0 if not, -1 if the control has no blocks.
	virtual int IsBlockStart(int index) { UNREFERENCED_PARAMETER(index); return -1; }
	// 1 if a character starts a line as drawn, 0 if not, -1 to use the
	// TextBox's own lines (a rich text box's lines to TextBox are its blocks).
	virtual int IsLineStart(int index) { UNREFERENCED_PARAMETER(index); return -1; }
	// The link the index is in, or { -1, -1 } for none.
	virtual Range GetLinkRange(int index) { UNREFERENCED_PARAMETER(index); return Range(-1, -1); }
	virtual bool IsReadOnly() { return false; }
	// One screen rectangle for each drawn line of the range, empty if unknown.
	virtual std::vector<UiaRect> GetRangeBounds(int start, int end) { UNREFERENCED_PARAMETER(start); UNREFERENCED_PARAMETER(end); return std::vector<UiaRect>(); }

	void NotifySelectionChanged();
	void NotifyTextChanged();
};
