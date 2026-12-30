#include "StdAfx.h"
#include "RenameDlg.h"
#include "NLS.h"

LRESULT CRenameDlg::OnInitDialog(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
	m_style.Apply(m_hWnd, IDOK);
	this->CenterWindow(this->GetParent());
	this->SetWindowText(CNLS::GetString(_T("Rename")));
	this->SetDlgItemText(IDC_LBL_RENAME, CNLS::GetString(_T("New file name:")));
	this->SetDlgItemText(IDOK, CNLS::GetString(_T("Rename")));
	this->SetDlgItemText(IDCANCEL, CNLS::GetString(_T("Cancel")));

	CEdit edtName(this->GetDlgItem(IDC_EDT_RENAME));
	edtName.LimitText(MAX_PATH - 1);
	edtName.SetWindowText(m_sFileTitle);
	// the extension normally stays the same
	int nPosExtension = m_sFileTitle.ReverseFind(_T('.'));
	edtName.SetFocus();
	edtName.SetSel(0, (nPosExtension > 0) ? nPosExtension : -1);
	return FALSE; // focus has been set
}

LRESULT CRenameDlg::OnOK(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/) {
	TCHAR sText[MAX_PATH];
	this->GetDlgItemText(IDC_EDT_RENAME, sText, MAX_PATH);
	m_sFileTitle = sText;
	m_sFileTitle.TrimLeft();
	m_sFileTitle.TrimRight();
	EndDialog(IDOK);
	return 0;
}

LRESULT CRenameDlg::OnCancel(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/) {
	EndDialog(IDCANCEL);
	return 0;
}
