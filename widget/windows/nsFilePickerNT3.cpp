/* -*- Mode: C++; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*-
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

#include "nsFilePickerNT3.h"

#include <commdlg.h>

#include "mozilla/UniquePtr.h"
#include "nsArrayEnumerator.h"
#include "nsCRT.h"
#include "nsIDocShell.h"
#include "nsILoadContext.h"
#include "nsIURI.h"
#include "nsNetUtil.h"
#include "nsPIDOMWindow.h"
#include "nsWindow.h"

#ifndef OFN_EXPLORER
#define OFN_EXPLORER 0x00080000
#endif
#ifndef OFN_LONGNAMES
#define OFN_LONGNAMES 0x00200000
#endif

static const uint32_t kFileBufferLength = 4096;
static const wchar_t kFolderPlaceholder[] = L"(this folder)";

nsString* nsFilePicker::sLastUsedDirectory = nullptr;

// The dialogs with the Explorer layout are in Windows NT 4.0 and later.
// The older dialog gives a multiple selection as short names with
// spaces between them.
static bool
HasExplorerDialogs()
{
  return LOBYTE(LOWORD(::GetVersion())) >= 4;
}

namespace {

class AutoPickerState
{
public:
  explicit AutoPickerState(nsIWidget* aWidget)
    : mWindow(static_cast<nsWindow*>(aWidget))
  {
    if (mWindow) {
      mWindow->SuppressBlurEvents(true);
      mWindow->PickerOpen();
    }
  }

  ~AutoPickerState()
  {
    if (mWindow) {
      mWindow->PickerClosed();
      mWindow->SuppressBlurEvents(false);
    }
  }

private:
  RefPtr<nsWindow> mWindow;
};

} // namespace

nsFilePicker::nsFilePicker()
  : mSelectedType(1)
{
}

NS_IMPL_ISUPPORTS(nsFilePicker, nsIFilePicker)

NS_IMETHODIMP
nsFilePicker::Init(mozIDOMWindowProxy* aParent, const nsAString& aTitle,
                   int16_t aMode, bool aRequireInteraction)
{
  nsCOMPtr<nsPIDOMWindowOuter> window = do_QueryInterface(aParent);
  nsIDocShell* docShell = window ? window->GetDocShell() : nullptr;
  mLoadContext = do_QueryInterface(docShell);
  return nsBaseFilePicker::Init(aParent, aTitle, aMode);
}

void
nsFilePicker::InitNative(nsIWidget* aParent, const nsAString& aTitle)
{
  mParentWidget = aParent;
  mTitle.Assign(aTitle);
}

NS_IMETHODIMP
nsFilePicker::AppendFilter(const nsAString& aTitle, const nsAString& aFilter)
{
  nsAutoString pattern(aFilter);
  if (pattern.EqualsLiteral("..apps")) {
    pattern.AssignLiteral("*.exe;*.com");
  } else {
    pattern.StripWhitespace();
    pattern.ReplaceChar('%', '_');
    if (pattern.EqualsLiteral("*")) {
      pattern.AppendLiteral(".*");
    }
  }
  mFilterList.Append(aTitle.IsEmpty() ? pattern : nsAutoString(aTitle));
  mFilterList.Append(char16_t(0));
  mFilterList.Append(pattern);
  mFilterList.Append(char16_t(0));
  return NS_OK;
}

void
nsFilePicker::AppendFile(const nsAString& aPath)
{
  nsCOMPtr<nsIFile> file;
  if (NS_SUCCEEDED(NS_NewLocalFile(aPath, false, getter_AddRefs(file)))) {
    mFiles.AppendObject(file);
  }
}

bool
nsFilePicker::ShowDialog(const nsString& aInitialDir)
{
  auto buffer = mozilla::MakeUnique<wchar_t[]>(kFileBufferLength);
  const bool folder = mMode == modeGetFolder;
  const bool explorer = HasExplorerDialogs();

  // The common dialog has no folder mode: the user goes to the folder
  // and accepts a name that is not examined.
  nsAutoString name(folder ? nsAutoString(kFolderPlaceholder) : mDefaultFilename);
  if (name.Length() >= kFileBufferLength) {
    name.Truncate();
  }
  wcscpy(buffer.get(), name.get());

  nsAutoString extension(mDefaultExtension);
  extension.Trim(".", true, false);

  OPENFILENAMEW ofn;
  memset(&ofn, 0, sizeof(ofn));
  ofn.lStructSize = sizeof(ofn);
  ofn.hwndOwner = mParentWidget
    ? static_cast<HWND>(mParentWidget->GetNativeData(NS_NATIVE_TMP_WINDOW))
    : nullptr;
  ofn.lpstrFile = buffer.get();
  ofn.nMaxFile = kFileBufferLength;
  ofn.lpstrTitle = mTitle.get();
  ofn.lpstrInitialDir = aInitialDir.IsEmpty() ? nullptr : aInitialDir.get();
  if (!folder && !mFilterList.IsEmpty()) {
    // The list ends with the null character of the string itself.
    ofn.lpstrFilter = mFilterList.get();
    ofn.nFilterIndex = mSelectedType;
  }
  if (!extension.IsEmpty()) {
    ofn.lpstrDefExt = extension.get();
  }
  ofn.Flags = OFN_HIDEREADONLY | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR |
              OFN_LONGNAMES | (explorer ? OFN_EXPLORER : 0);

  BOOL accepted;
  {
    AutoPickerState state(mParentWidget);
    switch (mMode) {
      case modeOpenMultiple:
        ofn.Flags |= OFN_ALLOWMULTISELECT | OFN_FILEMUSTEXIST;
        accepted = ::GetOpenFileNameW(&ofn);
        break;
      case modeOpen:
        ofn.Flags |= OFN_FILEMUSTEXIST;
        accepted = ::GetOpenFileNameW(&ofn);
        break;
      case modeGetFolder:
        ofn.Flags |= OFN_NOVALIDATE;
        accepted = ::GetOpenFileNameW(&ofn);
        break;
      case modeSave:
        ofn.Flags |= OFN_NOREADONLYRETURN | OFN_OVERWRITEPROMPT;
        accepted = ::GetSaveFileNameW(&ofn);
        break;
      default:
        return false;
    }
  }
  if (ofn.hwndOwner) {
    ::DestroyWindow(ofn.hwndOwner);
  }
  if (!accepted) {
    return false;
  }
  mSelectedType = static_cast<int16_t>(ofn.nFilterIndex);

  const wchar_t* result = buffer.get();
  if (folder) {
    mUnicodeFile.Assign(result, ofn.nFileOffset > 0 ? ofn.nFileOffset - 1 : 0);
    // A root directory keeps its backslash.
    if (mUnicodeFile.Length() == 2 && mUnicodeFile.CharAt(1) == ':') {
      mUnicodeFile.Append('\\');
    }
    return !mUnicodeFile.IsEmpty();
  }

  const wchar_t separator = explorer ? L'\0' : L' ';
  const bool multiple = mMode == modeOpenMultiple && ofn.nFileOffset > 0 &&
                        result[ofn.nFileOffset - 1] == separator;
  if (!multiple) {
    mUnicodeFile.Assign(result);
    if (mMode == modeOpenMultiple) {
      AppendFile(mUnicodeFile);
    }
    return true;
  }

  // The directory, then the names of the files in it.
  nsAutoString directory(result, ofn.nFileOffset - 1);
  if (directory.Last() != '\\') {
    directory.Append('\\');
  }
  const wchar_t* current = result + ofn.nFileOffset;
  while (*current) {
    const wchar_t* end = current;
    while (*end && *end != separator) {
      ++end;
    }
    AppendFile(directory + nsDependentSubstring(current, end));
    current = *end || explorer ? end + 1 : end;
  }
  if (mFiles.Count() > 0) {
    mFiles[0]->GetPath(mUnicodeFile);
  }
  return mFiles.Count() > 0;
}

void
nsFilePicker::RememberLastUsedDirectory()
{
  if (mLoadContext && mLoadContext->UsePrivateBrowsing()) {
    return;
  }

  nsCOMPtr<nsIFile> file;
  if (NS_FAILED(NS_NewLocalFile(mUnicodeFile, false, getter_AddRefs(file)))) {
    return;
  }
  nsCOMPtr<nsIFile> directory;
  if (mMode == modeGetFolder) {
    directory = file;
  } else if (NS_FAILED(file->GetParent(getter_AddRefs(directory))) || !directory) {
    return;
  }
  nsAutoString path;
  if (NS_FAILED(directory->GetPath(path)) || path.IsEmpty()) {
    return;
  }
  mDisplayDirectory = directory;
  if (!sLastUsedDirectory) {
    sLastUsedDirectory = new nsString();
  }
  sLastUsedDirectory->Assign(path);
}

NS_IMETHODIMP
nsFilePicker::Show(int16_t* aReturnVal)
{
  NS_ENSURE_ARG_POINTER(aReturnVal);
  *aReturnVal = returnCancel;

  nsAutoString initialDir;
  if (mDisplayDirectory) {
    mDisplayDirectory->GetPath(initialDir);
  }
  if (initialDir.IsEmpty() && sLastUsedDirectory) {
    initialDir = *sLastUsedDirectory;
  }

  mUnicodeFile.Truncate();
  mFiles.Clear();
  if (!ShowDialog(initialDir)) {
    return NS_OK;
  }
  RememberLastUsedDirectory();

  *aReturnVal = returnOK;
  if (mMode == modeSave) {
    nsCOMPtr<nsIFile> file;
    bool exists = false;
    if (NS_SUCCEEDED(NS_NewLocalFile(mUnicodeFile, false, getter_AddRefs(file))) &&
        NS_SUCCEEDED(file->Exists(&exists)) && exists) {
      *aReturnVal = returnReplace;
    }
  }
  return NS_OK;
}

NS_IMETHODIMP
nsFilePicker::GetFile(nsIFile** aFile)
{
  NS_ENSURE_ARG_POINTER(aFile);
  *aFile = nullptr;
  if (mUnicodeFile.IsEmpty()) {
    return NS_OK;
  }
  return NS_NewLocalFile(mUnicodeFile, false, aFile);
}

NS_IMETHODIMP
nsFilePicker::GetFileURL(nsIURI** aFileURL)
{
  *aFileURL = nullptr;
  nsCOMPtr<nsIFile> file;
  nsresult rv = GetFile(getter_AddRefs(file));
  if (!file) {
    return rv;
  }
  return NS_NewFileURI(aFileURL, file);
}

NS_IMETHODIMP
nsFilePicker::GetFiles(nsISimpleEnumerator** aFiles)
{
  NS_ENSURE_ARG_POINTER(aFiles);
  return NS_NewArrayEnumerator(aFiles, mFiles);
}

NS_IMETHODIMP
nsFilePicker::SetDefaultString(const nsAString& aString)
{
  mDefaultFilename.Assign(aString);
  int32_t nameIndex = mDefaultFilename.RFindChar('\\');
  if (nameIndex != kNotFound) {
    mDefaultFilename.Cut(0, nameIndex + 1);
  }
  mDefaultFilename.ReplaceChar(FILE_ILLEGAL_CHARACTERS, '-');
  return NS_OK;
}

NS_IMETHODIMP
nsFilePicker::GetDefaultString(nsAString& aString)
{
  return NS_ERROR_FAILURE;
}

NS_IMETHODIMP
nsFilePicker::GetDefaultExtension(nsAString& aExtension)
{
  aExtension = mDefaultExtension;
  return NS_OK;
}

NS_IMETHODIMP
nsFilePicker::SetDefaultExtension(const nsAString& aExtension)
{
  mDefaultExtension = aExtension;
  return NS_OK;
}

NS_IMETHODIMP
nsFilePicker::GetFilterIndex(int32_t* aFilterIndex)
{
  *aFilterIndex = mSelectedType - 1;
  return NS_OK;
}

NS_IMETHODIMP
nsFilePicker::SetFilterIndex(int32_t aFilterIndex)
{
  mSelectedType = aFilterIndex + 1;
  return NS_OK;
}
