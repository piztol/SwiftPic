#include "StdAfx.h"
#include "MessageDlg.h"
#include "resource.h"
#include "MainDlg.h"
#include "ModeBarCtl.h"
#include "ModeBarPanel.h"
#include "SaveChangesDlg.h"
#include "AdjustPanelCtl.h"
#include "EXIFDisplayCtl.h"
#include "AnnotationPanelCtl.h"
#include "CropPanelCtl.h"
#include "TiltCorrectionPanelCtl.h"
#include "NavigationPanelCtl.h"
#include "NavigationPanel.h"
#include "HelpersGUI.h"
#include "UITheme.h"
#include "KeyMap.h"
#include "Helpers.h"
#include "JPEGImage.h"
#include "ProcessParams.h"
#include "NLS.h"

// Commands of the menu to save that only exist in this menu
namespace {
	class CModeFooterCtl : public CPanelController {
	public:
		CModeFooterCtl(CMainDlg* pMainDlg, CModeBarCtl* pModeBarCtl) : CPanelController(pMainDlg, false) { m_pModeBarCtl = pModeBarCtl; }
		void SetPanel(CPanel* pPanel) { m_pPanel = pPanel; }
		virtual float DimFactor() { return 0.0f; }
		virtual bool IsVisible() { return m_pModeBarCtl->IsVisible() && m_pModeBarCtl->GetMode() != CModeBarCtl::Mode_Info &&
			!m_pMainDlg->GetTiltCorrectionPanelCtl()->IsVisible(); } // this panel has its own buttons
		virtual bool IsActive() { return IsVisible(); }
		virtual void SetVisible(bool bVisible) {}
		virtual void SetActive(bool bActive) {}
	private:
		CModeBarCtl* m_pModeBarCtl;
	};
}

CModeBarCtl::CModeBarCtl(CMainDlg* pMainDlg) : CPanelController(pMainDlg, false) {
	m_nSwitching = 0;
	m_bAskingToSave = false;
	m_bToView = false;
	m_bBackToEditing = false;
	m_eLastMode = Mode_Adjust;
	CModeFooterCtl* pFooterCtl = new CModeFooterCtl(pMainDlg, this);
	m_pFooterCtl = pFooterCtl;
	m_pPanel = m_pModeBarPanel = new CModeBarPanel(pMainDlg->GetHWND(), this, false);
	m_pFooterPanel = new CModeBarPanel(pMainDlg->GetHWND(), pFooterCtl, true);
	pFooterCtl->SetPanel(m_pFooterPanel);
	for (int nID = 0; nID < CModeBarPanel::NUM_BUTTONS; nID++) {
		CModeBarPanel* pPanel = (nID < CModeBarPanel::ID_btnCopy) ? m_pModeBarPanel : m_pFooterPanel;
		pPanel->GetButton(nID)->SetButtonPressedHandler(&OnButton, this, nID);
	}
	m_pModeBarPanel->GetButton(CModeBarPanel::ID_btnCompare)->SetHoldHandler(&OnCompare);
}

CModeBarCtl::~CModeBarCtl() {
	delete m_pModeBarPanel;
	m_pModeBarPanel = NULL;
	delete m_pFooterPanel;
	m_pFooterPanel = NULL;
}

bool CModeBarCtl::IsPointInPanel(CPoint pt) {
	return IsVisible() && (PanelRect().PtInRect(pt) || m_pFooterCtl->PanelRect().PtInRect(pt));
}

void CModeBarCtl::EnterLastMode() {
	if (IsEditing()) {
		return;
	}
	SwitchTo(m_eLastMode);
}

CModeBarCtl::EMode CModeBarCtl::GetMode() {
	if (m_pMainDlg->GetAnnotationPanelCtl()->IsVisible()) {
		return Mode_Annotate;
	}
	if (m_pMainDlg->GetCropPanelCtl()->IsStarted()) {
		return Mode_Crop; // also while the perspective is corrected
	}
	if (m_pMainDlg->GetAdjustPanelCtl()->IsVisible()) {
		return Mode_Adjust;
	}
	return (m_pMainDlg->GetEXIFDisplayCtl()->IsActive()) ? Mode_Info : Mode_View;
}

bool CModeBarCtl::IsVisible() {
	return GetMode() != Mode_View;
}


bool CModeBarCtl::CanOverwrite() {
	CJPEGImage* pImage = CurrentImage();
	// saving would lose the other frames of animations and multi page images
	if (pImage == NULL || pImage->IsClipboardImage() || pImage->IsAnimation() || pImage->IsReduced() || pImage->NumberOfFrames() > 1) {
		return false;
	}
	// The format of the file is kept, also if the file has a wrong ending
	LPCTSTR sFileName = m_pMainDlg->CurrentFileName(false);
	if (sFileName == NULL || Helpers::GetImageFormat(sFileName) == IF_CameraRAW) {
		return false;
	}
	switch (pImage->GetImageFormat()) {
	case IF_JPEG:
	case IF_WindowsBMP:
	case IF_PNG:
	case IF_TIFF:
	case IF_WEBP:
		return true;
	}
	return false;
}

bool CModeBarCtl::IsModified() {
	if (m_pMainDlg->IsImageEdited()) {
		return true;
	}
	switch (GetMode()) {
	case Mode_Crop:
		return m_pMainDlg->GetCropPanelCtl()->HasPendingChanges();
	case Mode_Annotate:
		return m_pMainDlg->GetAnnotationPanelCtl()->HasAnnotations() || m_pMainDlg->GetAnnotationPanelCtl()->IsTextEntered();
	}
	return false;
}

bool CModeBarCtl::HasUnsavedChanges() {
	if (m_pMainDlg->HasUnsavedEdits()) {
		return true;
	}
	switch (GetMode()) {
	case Mode_Crop:
		return m_pMainDlg->GetCropPanelCtl()->HasPendingChanges();
	case Mode_Annotate:
		return m_pMainDlg->GetAnnotationPanelCtl()->HasUnsavedAnnotations();
	}
	return false;
}

bool CModeBarCtl::SaveAs() {
	if (GetMode() == Mode_Annotate) {
		return m_pMainDlg->GetAnnotationPanelCtl()->Save();
	}
	return m_pMainDlg->SaveImage(); // also applies the crop frame
}

bool CModeBarCtl::QueryUnsavedChanges() {
	if (m_bAskingToSave) {
		return false; // e.g. another image is opened while the question is shown
	}
	if (GetMode() == Mode_Annotate) {
		m_pMainDlg->GetAnnotationPanelCtl()->PrepareOverwrite(); // accepts the text that is being edited
	}
	if (!HasUnsavedChanges()) {
		return true;
	}
	m_bAskingToSave = true;
	m_pMainDlg->MouseOn();
	bool bCanOverwrite = CanOverwrite();
	CString sQuestion(CurrentImage()->IsClipboardImage() ? CNLS::GetString(_T("Do you want to save the pasted image?")) :
		CNLS::GetString(_T("Do you want to save the changes to this image?")));
	CString sText;
	if (!CurrentImage()->IsClipboardImage()) {
		sText = m_pMainDlg->CurrentFileName(true);
	}
	if (bCanOverwrite) {
		sText += _T("\n");
		sText += CNLS::GetString(_T("\"Save\" overwrites the original file. This cannot be undone."));
	}
	CString sSave(CNLS::GetString(_T("Save"))), sSaveAs(CNLS::GetString(_T("Save as..."))), sDiscard(CNLS::GetString(_T("Discard")));
	bool bContinue = false;
	switch (SaveChanges::Ask(m_pMainDlg->GetHWND(), _T("SwiftPic"), sQuestion, sText, bCanOverwrite ? (LPCTSTR)sSave : NULL, sSaveAs, sDiscard, CNLS::GetString(_T("Cancel")))) {
	case SaveChanges::Answer_Save:
		bContinue = DoOverwrite(false);
		break;
	case SaveChanges::Answer_SaveAs:
		bContinue = SaveAs();
		break;
	case SaveChanges::Answer_Discard:
		bContinue = true;
		break;
	}
	m_bAskingToSave = false;
	return bContinue;
}

bool CModeBarCtl::DoOverwrite(bool bAsk) {
	// saving an unchanged image would only compress it again
	if (CurrentImage() == NULL || (!IsModified() && !CurrentImage()->IsClipboardImage())) {
		return false;
	}
	if (!CanOverwrite()) {
		if (GetMode() == Mode_View) {
			m_pMainDlg->ExecuteCommand(IDM_SAVE);
		} else {
			Save();
		}
		return false;
	}
	CString sFileName(m_pMainDlg->CurrentFileName(false));
	m_pMainDlg->MouseOn();
	if (bAsk && IDYES != CMessageDlg::ShowButtons(m_pMainDlg->GetHWND(), CNLS::GetString(_T("Overwrite the original file? This cannot be undone.")), sFileName, CNLS::GetString(_T("Save")), MB_ICONWARNING,
		{ { IDYES, CNLS::GetString(_T("Overwrite")) }, { IDCANCEL, CNLS::GetString(_T("Cancel")) } }, IDCANCEL, IDCANCEL)) {
		return false;
	}
	EMode eMode = GetMode();
	const Annotations::AnnotationList* pAnnotations = NULL;
	if (eMode == Mode_Crop) {
		if (!m_pMainDlg->GetCropPanelCtl()->ApplyPending()) {
			return false;
		}
	} else if (eMode == Mode_Annotate) {
		pAnnotations = m_pMainDlg->GetAnnotationPanelCtl()->PrepareOverwrite();
	}
	if (!m_pMainDlg->SaveImageNoPrompt(sFileName, pAnnotations, 0, CurrentImage()->GetImageFormat())) {
		return false; // stay in the edit mode, nothing is lost
	}
	if (eMode == Mode_Annotate) {
		m_pMainDlg->GetAnnotationPanelCtl()->SetSaved();
	}
	SwitchToView();
	// show what has been written to disk
	m_pMainDlg->SetKeepWindowSize(true);
	m_pMainDlg->ReloadImage(false);
	m_pMainDlg->SetKeepWindowSize(false);
	return true;
}

void CModeBarCtl::OnPrePaintMainDlg(HDC hPaintDC) {
	EMode eMode = GetMode();
	if (eMode == Mode_View) {
		return;
	}
	m_pModeBarPanel->GetButton(CModeBarPanel::ID_btnInfo)->SetActive(eMode == Mode_Info);
	for (int nID = CModeBarPanel::ID_btnAdjust; nID <= CModeBarPanel::ID_btnAnnotate; nID++) {
		m_pModeBarPanel->GetButton(nID)->SetShow(IsEditingAllowed(), false);
	}
	bool bToolbar = eMode != Mode_Info && !m_pMainDlg->GetTiltCorrectionPanelCtl()->IsVisible(); // this panel has its own buttons
	m_pModeBarPanel->ShowToolbar(bToolbar);
	if (eMode == Mode_Info) {
		m_pModeBarPanel->GetButton(CModeBarPanel::ID_btnAdjust)->SetActive(false);
		m_pModeBarPanel->GetButton(CModeBarPanel::ID_btnCrop)->SetActive(false);
		m_pModeBarPanel->GetButton(CModeBarPanel::ID_btnAnnotate)->SetActive(false);
		return;
	}
	// an edit mode has been started with a shortcut while the information was shown
	if (m_pMainDlg->GetEXIFDisplayCtl()->IsActive()) {
		SetInfoVisible(false);
	}
	m_eLastMode = eMode;
	m_pFooterPanel->GetButton(CModeBarPanel::ID_btnOverwrite)->SetGrayed(!CanOverwrite() || !IsModified());
	m_pModeBarPanel->GetButton(CModeBarPanel::ID_btnAdjust)->SetActive(eMode == Mode_Adjust);
	m_pModeBarPanel->GetButton(CModeBarPanel::ID_btnCrop)->SetActive(eMode == Mode_Crop);
	m_pModeBarPanel->GetButton(CModeBarPanel::ID_btnAnnotate)->SetActive(eMode == Mode_Annotate);
	m_pModeBarPanel->GetButton(CModeBarPanel::ID_btnCompare)->SetShow(bToolbar && eMode == Mode_Adjust, false);
	m_pModeBarPanel->GetButton(CModeBarPanel::ID_btnUndo)->SetGrayed(!CanUndo(false));
	m_pModeBarPanel->GetButton(CModeBarPanel::ID_btnRedo)->SetGrayed(!CanUndo(true));
	m_pModeBarPanel->GetButton(CModeBarPanel::ID_btnReset)->SetGrayed((eMode == Mode_Crop) ? !m_pMainDlg->GetCropPanelCtl()->CanReset() :
		(eMode == Mode_Annotate) ? !m_pMainDlg->GetAnnotationPanelCtl()->HasAnnotations() : !m_pMainDlg->AreAdjustmentsChanged());
	m_pModeBarPanel->GetButton(CModeBarPanel::ID_btnCompare)->SetGrayed(!m_pMainDlg->AreAdjustmentsChanged() && !m_pMainDlg->IsAutoContrast());
}

bool CModeBarCtl::IsEditingAllowed() {
	return CurrentImage() == NULL || !(CurrentImage()->IsAnimation() || CurrentImage()->IsReduced());
}

CString CModeBarCtl::GetNotEditableText() {
	return IsEditingAllowed() ? CString() : CString(CNLS::GetString(CurrentImage()->IsReduced() ? _T("This image is too large to edit or save") : _T("Animated images can't be edited")));
}

void CModeBarCtl::ShowEditingNotAllowed() {
	m_pMainDlg->ShowToast(GetNotEditableText());
}

void CModeBarCtl::AfterImageChanged() {
	EMode eMode = GetMode(), eNewMode;
	if (m_nSwitching > 0 || CurrentImage() == NULL) {
		return;
	}
	if (!IsEditingAllowed()) {
		if (!IsEditing()) {
			return;
		}
		m_eLastMode = eMode;
		m_bBackToEditing = true;
		eNewMode = Mode_Info;
	} else {
		bool bBackToEditing = m_bBackToEditing;
		m_bBackToEditing = false;
		if (!bBackToEditing || eMode != Mode_Info) {
			return;
		}
		eNewMode = m_eLastMode;
	}
	m_nSwitching++; // painted later, together with the new image
	SwitchTo(eNewMode);
	m_nSwitching--;
	InvalidateMainDlg();
}

bool CModeBarCtl::SwitchTo(EMode eMode) {
	if (eMode != Mode_View && eMode != Mode_Info && !IsEditingAllowed()) {
		ShowEditingNotAllowed();
		return false;
	}
	m_pMainDlg->GetTiltCorrectionPanelCtl()->SetVisible(false);
	EMode eOldMode = GetMode();
	if (eMode == eOldMode) {
		return true;
	}
	m_nSwitching++;
	m_pMainDlg->SetKeepEditLayout(eOldMode != Mode_View && eMode != Mode_View);
	bool bOk = LeaveMode(eOldMode);
	if (bOk) {
		if (eMode != Mode_Adjust) {
			m_pMainDlg->GetAdjustPanelCtl()->SetOpen(false);
		}
		if (m_pMainDlg->GetCurrentImage() != NULL) {
			EnterMode(eMode);
		}
	}
	m_nSwitching--;
	m_pMainDlg->SetKeepEditLayout(false);
	m_pMainDlg->AfterDockedPanelToggled(); // does nothing if the layout is still correct
	UpdateMainWindow();
	return bOk;
}

bool CModeBarCtl::LeaveMode(EMode eOldMode) {
	if (eOldMode == Mode_Annotate) {
		m_pMainDlg->GetAnnotationPanelCtl()->Close();
		if (m_pMainDlg->GetAnnotationPanelCtl()->IsVisible()) {
			return false; // user wants to continue annotating
		}
	} else if (eOldMode == Mode_Info) {
		SetInfoVisible(false);
	} else if (eOldMode == Mode_Crop) {
		// SwitchToView() has already discarded the frame, so this only asks when switching to another tab
		if (m_pMainDlg->GetCropPanelCtl()->HasPendingChanges()) {
			m_pMainDlg->MouseOn();
			int nResult = CMessageDlg::ShowButtons(m_pMainDlg->GetHWND(), CNLS::GetString(_T("Apply the crop before switching?")), _T(""), CNLS::GetString(_T("Crop")), MB_ICONQUESTION,
				{ { IDYES, CNLS::GetString(_T("Apply")) }, { IDNO, CNLS::GetString(_T("Discard")) }, { IDCANCEL, CNLS::GetString(_T("Cancel")) } }, IDYES, IDCANCEL);
			if (nResult == IDYES) {
				m_pMainDlg->GetCropPanelCtl()->ApplyPending();
			} else if (nResult != IDNO) {
				return false; // stay in crop mode
			}
		}
		m_pMainDlg->GetCropPanelCtl()->SetVisible(false);
	}
	return true;
}

void CModeBarCtl::EnterMode(EMode eMode) {
	switch (eMode) {
	case Mode_Adjust:
		m_pMainDlg->GetAdjustPanelCtl()->SetOpen(true);
		break;
	case Mode_Crop:
		m_pMainDlg->GetCropPanelCtl()->SetVisible(true);
		break;
	case Mode_Annotate:
		m_pMainDlg->GetAnnotationPanelCtl()->SetVisible(true);
		break;
	case Mode_Info:
		SetInfoVisible(true);
		break;
	}
}

void CModeBarCtl::SetInfoVisible(bool bVisible) {
	m_pMainDlg->GetEXIFDisplayCtl()->SetActive(bVisible);
	m_pMainDlg->GetNavPanelCtl()->SetButtonActive(CNavigationPanel::ID_btnShowInfo, bVisible);
}

void CModeBarCtl::SwitchToView() {
	m_nSwitching++;
	m_pMainDlg->GetTiltCorrectionPanelCtl()->SetVisible(false);
	if (GetMode() == Mode_Crop) {
		m_pMainDlg->GetCropPanelCtl()->Close();
	}
	m_bToView = true;
	SwitchTo(Mode_View);
	m_bToView = false;
	m_nSwitching--;
	UpdateMainWindow();
}

void CModeBarCtl::UpdateMainWindow() {
	if (m_nSwitching == 0) {
		m_pMainDlg->Invalidate(FALSE);
		m_pMainDlg->UpdateWindow();
	}
}

bool CModeBarCtl::CanUndo(bool bRedo) {
	EMode eMode = GetMode();
	if (eMode == Mode_Annotate) {
		CAnnotationPanelCtl* pCtl = m_pMainDlg->GetAnnotationPanelCtl();
		return (bRedo ? pCtl->CanRedo() : pCtl->CanUndo()) || (!pCtl->HasAnnotations() && m_pMainDlg->CanUndoEdit(bRedo));
	}
	if (eMode == Mode_Crop && m_pMainDlg->GetCropPanelCtl()->HasPendingChanges()) {
		return !bRedo;
	}
	return m_pMainDlg->CanUndoEdit(bRedo);
}

void CModeBarCtl::Undo(bool bRedo) {
	if (m_pMainDlg->GetTiltCorrectionPanelCtl()->IsVisible() || !CanUndo(bRedo)) {
		return;
	}
	EMode eMode = GetMode();
	if (eMode == Mode_Annotate) {
		CAnnotationPanelCtl* pCtl = m_pMainDlg->GetAnnotationPanelCtl();
		if (bRedo ? pCtl->CanRedo() : pCtl->CanUndo()) {
			if (bRedo) pCtl->Redo(); else pCtl->Undo();
		} else {
			pCtl->UndoImage(bRedo);
		}
	} else if (eMode == Mode_Crop && m_pMainDlg->GetCropPanelCtl()->HasPendingChanges()) {
		m_pMainDlg->GetCropPanelCtl()->Reset(); // only the frame and the angle
	} else {
		m_pMainDlg->UndoEdit(bRedo);
	}
}

void CModeBarCtl::InvalidateButtons() {
	m_pMainDlg->InvalidateRect(PanelRect(), FALSE);
	m_pMainDlg->InvalidateRect(m_pFooterCtl->PanelRect(), FALSE);
}

void CModeBarCtl::Reset() {
	switch (GetMode()) {
	case Mode_Adjust:
		m_pMainDlg->ResetAdjustments();
		break;
	case Mode_Crop:
		m_pMainDlg->GetCropPanelCtl()->Reset();
		break;
	case Mode_Annotate:
		m_pMainDlg->GetAnnotationPanelCtl()->Reset();
		break;
	}
}

void CModeBarCtl::Copy() {
	switch (GetMode()) {
	case Mode_Adjust:
		m_pMainDlg->ExecuteCommand(IDM_COPY_FULL);
		break;
	case Mode_Crop:
		m_pMainDlg->GetCropPanelCtl()->Copy();
		break;
	case Mode_Annotate:
		m_pMainDlg->GetAnnotationPanelCtl()->Copy();
		break;
	}
}

void CModeBarCtl::Save() {
	switch (GetMode()) {
	case Mode_Adjust:
		m_pMainDlg->ExecuteCommand(IDM_SAVE);
		break;
	case Mode_Crop:
		m_pMainDlg->GetCropPanelCtl()->SaveCopy();
		break;
	case Mode_Annotate:
		m_pMainDlg->GetAnnotationPanelCtl()->Save();
		break;
	}
}

void CModeBarCtl::OnButton(void* pContext, int nParameter, CButtonCtrl & sender) {
	CModeBarCtl* pThis = (CModeBarCtl*)pContext;
	if (sender.IsGrayed()) {
		return;
	}
	pThis->m_pModeBarPanel->GetTooltipMgr().RemoveActiveTooltip();
	pThis->m_pFooterPanel->GetTooltipMgr().RemoveActiveTooltip();
	switch (nParameter) {
	case CModeBarPanel::ID_btnBack:
		pThis->SwitchToView();
		break;
	case CModeBarPanel::ID_btnAdjust:
		pThis->SwitchTo(Mode_Adjust);
		break;
	case CModeBarPanel::ID_btnCrop:
		pThis->SwitchTo(Mode_Crop);
		break;
	case CModeBarPanel::ID_btnAnnotate:
		pThis->SwitchTo(Mode_Annotate);
		break;
	case CModeBarPanel::ID_btnInfo:
		pThis->SwitchTo(Mode_Info);
		break;
	case CModeBarPanel::ID_btnUndo:
	case CModeBarPanel::ID_btnRedo:
		pThis->Undo(nParameter == CModeBarPanel::ID_btnRedo);
		break;
	case CModeBarPanel::ID_btnReset:
		pThis->Reset();
		break;
	case CModeBarPanel::ID_btnCopy:
		pThis->Copy();
		break;
	case CModeBarPanel::ID_btnOverwrite:
		pThis->Overwrite();
		break;
	case CModeBarPanel::ID_btnSave:
		pThis->Save();
		break;
	}
}

void CModeBarCtl::OnCompare(void* pContext, int nParameter, CButtonCtrl & sender) {
	((CModeBarCtl*)pContext)->m_pMainDlg->SetShowOriginal(sender.IsPressed() && !sender.IsGrayed());
}
