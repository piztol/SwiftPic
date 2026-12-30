#pragma once

// Question shown before changes to an image get lost
namespace SaveChanges {
	enum EAnswer { Answer_Cancel, Answer_Save, Answer_SaveAs, Answer_Discard };

	// The button to save is not shown if sSave is NULL
	EAnswer Ask(HWND hWnd, LPCWSTR sTitle, LPCWSTR sQuestion, LPCWSTR sText, LPCWSTR sSave, LPCWSTR sSaveAs, LPCWSTR sDiscard, LPCWSTR sCancel);
}