#include "StdAfx.h"
#include "SaveChangesDlg.h"
#include "MessageDlg.h"

SaveChanges::EAnswer SaveChanges::Ask(HWND hWnd, LPCWSTR sTitle, LPCWSTR sQuestion, LPCWSTR sText, LPCWSTR sSave, LPCWSTR sSaveAs, LPCWSTR sDiscard, LPCWSTR sCancel) {
	const int ID_SAVE = 101, ID_SAVEAS = 102, ID_DISCARD = 103;
	std::vector<CMessageDlg::Button> buttons;
	if (sSave != NULL) {
		buttons.push_back({ ID_SAVE, sSave });
	}
	buttons.push_back({ ID_SAVEAS, sSaveAs });
	buttons.push_back({ ID_DISCARD, sDiscard });
	buttons.push_back({ IDCANCEL, sCancel });
	// the default button never overwrites a file
	switch (CMessageDlg::ShowButtons(hWnd, sQuestion, sText, sTitle, 0, buttons, ID_SAVEAS, IDCANCEL)) {
	case ID_SAVE:
		return Answer_Save;
	case ID_SAVEAS:
		return Answer_SaveAs;
	case ID_DISCARD:
		return Answer_Discard;
	}
	return Answer_Cancel;
}