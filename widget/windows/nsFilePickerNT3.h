/* -*- Mode: C++; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*-
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

/* The file picker for Windows NT 3.x: the common dialogs GetOpenFileName
 * and GetSaveFileName, in place of the shell dialog of Windows Vista. */

#ifndef nsFilePickerNT3_h__
#define nsFilePickerNT3_h__

#include <windows.h>

#include "nsBaseFilePicker.h"
#include "nsCOMArray.h"
#include "nsIFile.h"
#include "nsISimpleEnumerator.h"
#include "nsString.h"

class nsILoadContext;

class nsFilePicker : public nsBaseFilePicker
{
  virtual ~nsFilePicker() = default;

public:
  nsFilePicker();

  NS_DECL_ISUPPORTS

  NS_IMETHOD Init(mozIDOMWindowProxy* aParent, const nsAString& aTitle,
                  int16_t aMode, bool aRequireInteraction = false) override;
  NS_IMETHOD GetDefaultString(nsAString& aDefaultString) override;
  NS_IMETHOD SetDefaultString(const nsAString& aDefaultString) override;
  NS_IMETHOD GetDefaultExtension(nsAString& aDefaultExtension) override;
  NS_IMETHOD SetDefaultExtension(const nsAString& aDefaultExtension) override;
  NS_IMETHOD GetFilterIndex(int32_t* aFilterIndex) override;
  NS_IMETHOD SetFilterIndex(int32_t aFilterIndex) override;
  NS_IMETHOD GetFile(nsIFile** aFile) override;
  NS_IMETHOD GetFileURL(nsIURI** aFileURL) override;
  NS_IMETHOD GetFiles(nsISimpleEnumerator** aFiles) override;
  NS_IMETHOD Show(int16_t* aReturnVal) override;
  NS_IMETHOD AppendFilter(const nsAString& aTitle,
                          const nsAString& aFilter) override;

protected:
  void InitNative(nsIWidget* aParent, const nsAString& aTitle) override;
  bool ShowDialog(const nsString& aInitialDir);
  void AppendFile(const nsAString& aPath);
  void RememberLastUsedDirectory();

  nsCOMPtr<nsILoadContext> mLoadContext;
  nsCOMPtr<nsIWidget> mParentWidget;
  nsString mTitle;
  nsString mDefaultFilename;
  nsString mDefaultExtension;
  // Pairs of title and pattern, each with a null character at its end.
  nsString mFilterList;
  int16_t mSelectedType;
  nsString mUnicodeFile;
  nsCOMArray<nsIFile> mFiles;

  static nsString* sLastUsedDirectory;
};

#endif // nsFilePickerNT3_h__
