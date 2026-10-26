/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

/* Windows NT 3.x has no audio sessions. */

#include "nsID.h"
#include "AudioSession.h"

namespace mozilla {
namespace widget {

nsresult
StartAudioSession()
{
  return NS_OK;
}

nsresult
StopAudioSession()
{
  return NS_OK;
}

nsresult
GetAudioSessionData(nsID& aID, nsString& aSessionName, nsString& aIconPath)
{
  return NS_ERROR_NOT_AVAILABLE;
}

nsresult
RecvAudioSessionData(const nsID& aID, const nsString& aSessionName,
                     const nsString& aIconPath)
{
  return NS_ERROR_NOT_AVAILABLE;
}

} // namespace widget
} // namespace mozilla
