# MicFlow Lite 2.4.1

Copyright (C) 2026 MicFlow contributors

This program is free software. You can redistribute it and modify it under
version 3 of the GNU General Public License as published by the Free Software
Foundation (GPL-3.0-only). This distribution comes without any warranty,
including the implied warranties of merchantability and fitness for a
particular purpose. See LICENSE for the full terms.

Source, editable model weights, presets and build scripts for this release
are available without charge at
https://github.com/sditr0414/MicFlow/tree/v2.4.1

The application uses PortAudio with the GPLv3 option of the Steinberg ASIO
SDK. ASIO is a registered trademark of Steinberg Media Technologies GmbH.
VST is a trademark of Steinberg Media Technologies GmbH. No hardware driver
is included. The VST3 plug-in uses the host's audio engine.

MicFlow adapts RNNoise processing to expose the pitch and spectral frames
to the enhancement model. The ASIO header uses a 32-bit Windows long to
match the PortAudio callback ABI. Changes are included in the source.

Third-party components retain their own notices and licenses.
See THIRD_PARTY.txt and the corresponding third_party directories in the source.
