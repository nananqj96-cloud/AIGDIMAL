// ============================================================================
//  build_id.h -- the stamp shown in every dialog.
//
//  A screenshot of a failure is only useful if it says which build produced it.
//  build-22 and earlier printed "cannot open, stash or write the boot sector";
//  that string no longer exists. If a dialog still shows it, the exe is old.
// ============================================================================
#pragma once
#define KIC_BUILD_ID L"build-26"
