# v0.3.0 — USB regression test

Owner report: MP_VERSION=0.3.0, MP_SD_MOUNTED=1, MP_SD_TEST_OK=1, READBACK_OK. Directory tree 22 entries, no truncation. All 16 library samples independently verified against SHA256 and sizes. APRS cache UNCHANGED, clock synchronized, slot A valid, sequence 1, one saved and one restored position, no expired/invalid records, zero session writes. SD_REGRESSION_TEST_OK=1, USB_CONSOLE_OK=1, MULTIPANEL_V030_USB_TEST_OK=1.

USB regression accepted. Local FILES rendering, touch, joystick, pagination, sorting, file details, navigation and APRS display remain pending physical UI acceptance. Do not infer UI acceptance from USB tree listing. Existing samples and APRS cache preserved. Next stage v0.3.1 only after local FILES acceptance.

## Local hardware acceptance

Owner confirmed all 11 requested checks: FILES button on HOME, books (4 files), images (7 files), NEXT/PREV, documents (5 files), NAME/TYPE/SIZE sort, sample-pl.epub info (6437 bytes), UP navigation, joystick, return HOME, APRS operation. Together with the prior USB regression report, v0.3.0 is accepted for the tested scope. Touch operation was not separately reported in this checklist; no claim of exhaustive filesystem or fault-path acceptance. Proceed to local FILES ADMIN v0.3.1, retaining all existing functions and sample files.
