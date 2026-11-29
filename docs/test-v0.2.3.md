# v0.2.3 hardware acceptance — USB library installation

Owner report, 2026-11-29: PACKAGE_OK=1 FILES=16 BYTES=439457; MP_VERSION=0.2.3. MP SD CHECK LIBRARY and MOVE LIBRARY both returned OK; books, images, documents already in /multipanel. All 16 files written, each reported SD_SHA256_OK, FILES_ALREADY_VERIFIED=0, SAMPLES_INSTALL_OK=1.

| Directory | Files |
|---|---:|
| /multipanel/books | 4 |
| /multipanel/images | 7 |
| /multipanel/documents | 5 |

Successful binary and text file transfer over physical USB, COM9, with readback hash checks. Windows installer manifest parsing correction worked. No card removal or network upload required for this test. This report confirms successful installation, not all negative-path tests: existing-file skip, interrupted transfer cleanup, wrong hash rejection, persistence after reboot and full UI/APRS regression remain unconfirmed for this release. Reader/gallery format rendering is not yet implemented. Prior web upload and general SD maintenance acceptance remain separate.
