#pragma once

#include <memory>
#include <string>
#include <vector>

// Opens the current file with another program. The programs are those Windows knows for the type of the file.
class COpenWith {
public:
	COpenWith();
	~COpenWith();

	// Finds the programs for the type of the given file, must be called before the methods below
	void Load(LPCTSTR sFileName, int nIconSize);

	// Adds the programs, with the commands starting with IDM_OPEN_WITH_FIRST, and the command to choose another program.
	// The shortcut is shown for the program with the given index, -1 for none. The icons belong to this class.
	void FillMenu(HMENU hMenu, int nShortcutIndex, LPCTSTR sShortcut, LPCTSTR sChooseText);

	// The identifier of a program stays the same for all types of files. Find() returns -1 if there is no such program for the current type.
	LPCTSTR GetId(int nIndex) const;
	int Find(LPCTSTR sId) const;

	// Starts a program
	bool Open(int nIndex, LPCTSTR sFileName);

	// Windows shows its own window with all programs
	static void ChooseProgram(HWND hWnd, LPCTSTR sFileName);

private:
	struct Program;
	std::vector<std::unique_ptr<Program>> m_programs;

	COpenWith(const COpenWith&) = delete;
	COpenWith& operator=(const COpenWith&) = delete;
};
