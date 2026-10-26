/* -*- Mode: C++; tab-width: 20; indent-tabs-mode: nil; c-basic-offset: 4 -*- */
/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

/* gfxWindowsPlatform for Windows NT 3.x: GDI surfaces and GDI fonts, software
 * drawing and compositing. The system has no Direct3D, Direct2D, DirectWrite
 * or window manager composition (see gfxWindowsPlatform.cpp for those). */

#include "gfxWindowsPlatform.h"

#include "cairo.h"
#include "gfxImageSurface.h"
#include "gfxWindowsSurface.h"
#include "gfxGDIFontList.h"
#include "gfxGDIFont.h"
#include "gfxTextRun.h"
#include "gfxUserFontSet.h"
#include "gfxPrefs.h"
#include "gfx2DGlue.h"
#include "mozilla/Sprintf.h"
#include "mozilla/gfx/2D.h"
#include "nsTArray.h"
#include "nsUnicodeProperties.h"

using namespace mozilla;
using namespace mozilla::gfx;
using namespace mozilla::layers;
using namespace mozilla::unicode;

DCFromDrawTarget::DCFromDrawTarget(DrawTarget& aDrawTarget)
{
  mDC = nullptr;
  if (aDrawTarget.GetBackendType() == BackendType::CAIRO) {
    cairo_t* ctx = static_cast<cairo_t*>
      (aDrawTarget.GetNativeSurface(NativeSurfaceType::CAIRO_CONTEXT));
    if (ctx) {
      cairo_surface_t* surf = cairo_get_group_target(ctx);
      if (surf) {
        cairo_surface_type_t surfaceType = cairo_surface_get_type(surf);
        if (surfaceType == CAIRO_SURFACE_TYPE_WIN32 ||
            surfaceType == CAIRO_SURFACE_TYPE_WIN32_PRINTING) {
          mDC = cairo_win32_surface_get_dc(surf);
          mNeedsRelease = false;
          SaveDC(mDC);
          cairo_scaled_font_t* scaled = cairo_get_scaled_font(ctx);
          cairo_win32_scaled_font_select_font(scaled, mDC);
        }
      }
    }
  }

  if (!mDC) {
    // Get the whole screen DC:
    mDC = GetDC(nullptr);
    SetGraphicsMode(mDC, GM_ADVANCED);
    mNeedsRelease = true;
  }
}

Atomic<size_t> gfxWindowsPlatform::sD3D11SharedTextures;
Atomic<size_t> gfxWindowsPlatform::sD3D9SharedTextures;

gfxWindowsPlatform::gfxWindowsPlatform()
  : mRenderMode(RENDER_GDI)
{
  CoInitialize(nullptr);
}

gfxWindowsPlatform::~gfxWindowsPlatform()
{
  CoUninitialize();
}

void
gfxWindowsPlatform::InitAcceleration()
{
  gfxPlatform::InitAcceleration();
  UpdateRenderMode();
}

bool
gfxWindowsPlatform::CanUseHardwareVideoDecoding()
{
  return false;
}

bool
gfxWindowsPlatform::HandleDeviceReset()
{
  return false;
}

void
gfxWindowsPlatform::UpdateBackendPrefs()
{
  uint32_t canvasMask = BackendTypeBit(BackendType::CAIRO) |
                        BackendTypeBit(BackendType::SKIA);
  uint32_t contentMask = BackendTypeBit(BackendType::CAIRO) |
                         BackendTypeBit(BackendType::SKIA);
  InitBackendPrefs(canvasMask, BackendType::CAIRO,
                   contentMask, BackendType::CAIRO);
}

bool
gfxWindowsPlatform::IsDirect2DBackend()
{
  return false;
}

void
gfxWindowsPlatform::UpdateRenderMode()
{
  UpdateBackendPrefs();
}

mozilla::gfx::BackendType
gfxWindowsPlatform::GetContentBackendFor(mozilla::layers::LayersBackend aLayers)
{
  return gfxPlatform::GetDefaultContentBackend();
}

gfxPlatformFontList*
gfxWindowsPlatform::CreatePlatformFontList()
{
    gfxPlatformFontList *pfl = new gfxGDIFontList();

    if (NS_SUCCEEDED(pfl->InitFontList())) {
        return pfl;
    }

    gfxPlatformFontList::Shutdown();
    return nullptr;
}

already_AddRefed<gfxASurface>
gfxWindowsPlatform::CreateOffscreenSurface(const IntSize& aSize,
                                           gfxImageFormat aFormat)
{
    if (!Factory::AllowedSurfaceSize(aSize)) {
        return nullptr;
    }

    RefPtr<gfxASurface> surf = nullptr;

#ifdef CAIRO_HAS_WIN32_SURFACE
    if (mRenderMode == RENDER_GDI)
        surf = new gfxWindowsSurface(aSize, aFormat);
#endif

    if (!surf || surf->CairoStatus()) {
        surf = new gfxImageSurface(aSize, aFormat);
    }

    return surf.forget();
}

// The fonts of Windows NT 3.51 with the largest character sets.
static const char kFontArial[] = "Arial";
static const char kFontLucidaSansUnicode[] = "Lucida Sans Unicode";
static const char kFontSymbol[] = "Symbol";
static const char kFontWingdings[] = "Wingdings";

void
gfxWindowsPlatform::GetCommonFallbackFonts(uint32_t aCh, uint32_t aNextCh,
                                           Script aRunScript,
                                           nsTArray<const char*>& aFontList)
{
    aFontList.AppendElement(kFontArial);
    aFontList.AppendElement(kFontLucidaSansUnicode);
    aFontList.AppendElement(kFontSymbol);
    aFontList.AppendElement(kFontWingdings);
}

gfxFontGroup *
gfxWindowsPlatform::CreateFontGroup(const FontFamilyList& aFontFamilyList,
                                    const gfxFontStyle *aStyle,
                                    gfxTextPerfMetrics* aTextPerf,
                                    gfxUserFontSet *aUserFontSet,
                                    gfxFloat aDevToCssSize)
{
    return new gfxFontGroup(aFontFamilyList, aStyle, aTextPerf,
                            aUserFontSet, aDevToCssSize);
}

bool
gfxWindowsPlatform::IsFontFormatSupported(nsIURI *aFontURI, uint32_t aFormatFlags)
{
    // check for strange format flags
    NS_ASSERTION(!(aFormatFlags & gfxUserFontSet::FLAG_FORMAT_NOT_USED),
                 "strange font format hint set");

    // accept supported formats
    if (aFormatFlags & gfxUserFontSet::FLAG_FORMATS_COMMON) {
        return true;
    }

    // reject all other formats, known and unknown
    if (aFormatFlags != 0) {
        return false;
    }

    // no format hint set, need to look at data
    return true;
}

bool
gfxWindowsPlatform::DidRenderingDeviceReset(DeviceResetReason* aResetReason)
{
  return false;
}

void
gfxWindowsPlatform::CompositorUpdated()
{
  UpdateRenderMode();
}

void
gfxWindowsPlatform::SchedulePaintIfDeviceReset()
{
}

void
gfxWindowsPlatform::GetPlatformCMSOutputProfile(void* &mem, size_t &mem_size)
{
    // The system has no color management.
    mem = nullptr;
    mem_size = 0;
}

void
gfxWindowsPlatform::GetDLLVersion(char16ptr_t aDLLPath, nsAString& aVersion)
{
    DWORD versInfoSize, vers[4] = {0};
    DWORD unused = 0;
    // version info not available case
    aVersion.AssignLiteral(u"0.0.0.0");
    versInfoSize = GetFileVersionInfoSizeW(aDLLPath, &unused);
    AutoTArray<BYTE,512> versionInfo;

    if (versInfoSize == 0 ||
        !versionInfo.AppendElements(uint32_t(versInfoSize)))
    {
        return;
    }

    if (!GetFileVersionInfoW(aDLLPath, 0, versInfoSize,
           LPBYTE(versionInfo.Elements())))
    {
        return;
    }

    UINT len = 0;
    VS_FIXEDFILEINFO *fileInfo = nullptr;
    if (!VerQueryValueW(LPBYTE(versionInfo.Elements()), L"\\",
           (LPVOID *)&fileInfo, &len) ||
        len == 0 ||
        fileInfo == nullptr)
    {
        return;
    }

    DWORD fileVersMS = fileInfo->dwFileVersionMS;
    DWORD fileVersLS = fileInfo->dwFileVersionLS;

    vers[0] = HIWORD(fileVersMS);
    vers[1] = LOWORD(fileVersMS);
    vers[2] = HIWORD(fileVersLS);
    vers[3] = LOWORD(fileVersLS);

    char buf[256];
    SprintfLiteral(buf, "%u.%u.%u.%u", vers[0], vers[1], vers[2], vers[3]);
    aVersion.Assign(NS_ConvertUTF8toUTF16(buf));
}

void
gfxWindowsPlatform::GetCleartypeParams(nsTArray<ClearTypeParameterInfo>& aParams)
{
    aParams.Clear();
}

void
gfxWindowsPlatform::FontsPrefsChanged(const char *aPref)
{
    gfxPlatform::FontsPrefsChanged(aPref);
}

void
gfxWindowsPlatform::SetupClearTypeParams()
{
}

bool
gfxWindowsPlatform::IsOptimus()
{
    return false;
}

bool
gfxWindowsPlatform::DwmCompositionEnabled()
{
  return false;
}

already_AddRefed<mozilla::gfx::VsyncSource>
gfxWindowsPlatform::CreateHardwareVsyncSource()
{
  return gfxPlatform::CreateHardwareVsyncSource();
}

bool
gfxWindowsPlatform::SupportsApzTouchInput() const
{
  int value = gfxPrefs::TouchEventsEnabled();
  return value == 1 || value == 2;
}

void
gfxWindowsPlatform::GetAcceleratedCompositorBackends(nsTArray<LayersBackend>& aBackends)
{
}

void
gfxWindowsPlatform::ImportGPUDeviceData(const mozilla::gfx::GPUDeviceData& aData)
{
  gfxPlatform::ImportGPUDeviceData(aData);
}

void
gfxWindowsPlatform::ImportContentDeviceData(const mozilla::gfx::ContentDeviceData& aData)
{
  gfxPlatform::ImportContentDeviceData(aData);
}

void
gfxWindowsPlatform::BuildContentDeviceData(ContentDeviceData* aOut)
{
  gfxPlatform::BuildContentDeviceData(aOut);
}

bool
gfxWindowsPlatform::SupportsPluginDirectDXGIDrawing()
{
  return false;
}
