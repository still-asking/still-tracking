<!--
SPDX-FileCopyrightText: 2026 Still Asking SAS
SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception
-->

# License exception for sensor vendor SDKs

**Status:** DRAFT, may change in the future.

StillTracking is licensed under the GNU AGPL-3.0 or later (see [LICENSE](LICENSE.md))

StillTracking will use many vendors SDKs for various sensors and similar pieces of software that are all distributed under different licenses, some of them open-source and some of them closed source.
It is not allowed to modify or distribute closed-source code as part of another source code.

If we were to use AGPL-3.0 as is, it specifies that everything a program is linked with must be shared under the same terms, and so no one could distribute a build of StillTracking that supports a sensor with a closed vendor SDK.
This is why we add the exception.
It only covers linking with a SDK from a vendor.

**Everything else in AGPL-3.0-or-later applies.**

The exception is granted under section 7 of the AGPL. Its exact wording is in [LICENSES/LicenseRef-StillTracking-vendor-sdk-exception.txt](LICENSES/LicenseRef-StillTracking-vendor-sdk-exception.txt).
If this page and that text disagree, the text applies.
