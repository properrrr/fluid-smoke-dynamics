Fluid Smoke Dynamics - v4.1.14-proper.1

Tune tire smoke, dust and snow while you drive. This prerelease adds a standalone settings panel and lets you keep DLSS enabled with Ray Reconstruction off. If the renderer does not supply camera matrices, the mod uses the VISE camera instead.

Installation

Use VODKA Continued with VISE, an NVIDIA RTX GPU and DLSS enabled. Ray Reconstruction is optional. Use borderless or windowed mode for the overlay. The panel works independently of the VISE menu. VISE itself is still required.

1. Close the game. Back up your smoke settings outside the plugins folder.
2. Run only one smoke engine. Move any older fumee_drift.asi, fumee_drift_proper.asi, drift_smoke_menu.asi, Fluid Smoke Dynamics Light.asi and Fluid Smoke Menu.asi outside plugins.
3. Drag the plugins folder into your VODKA Continued folder. Both the smoke engine and menu are included. No separate download of the original smoke mod is needed. For a fresh install, copy all four files. For an upgrade, replace both ASIs and skip both INIs to preserve your settings. The included smoke INI uses the Realistic preset.
4. Start the game and press Ctrl + Shift + S. F9 remains available for the FPS counter.

Live adjustments

Click a category in the top-right panel, then drag a slider or click a switch. Driving stays active while the menu is open. Changes save automatically. Start with Overview for smoke amount, opacity and brightness. Try Performance if smoke affects your frame rate.

- Scroll with the mouse wheel or switch categories with Page Up and Page Down.
- Use Return to default to restore defaults or Undo session to revert this session’s edits. Confirm with a second press. Keyboard shortcuts are Ctrl + R and Ctrl + U respectively.
- On an Xbox controller, press LB + RB + D-pad Up to toggle the panel.
- Edit plugins/SmokeMenu.ini to change the shortcut or panel scale, then restart the game.

If smoke is missing, check plugins/Fluid Smoke Dynamics.log and confirm DLSS is on. This prerelease retains the tested binaries, so metadata and logs may still say Test 1 or Settings test.

Credits

- itdoesntmatterwhoiam (https://github.com/itdoesntmatterwhoiam/fluid-smoke-dynamics) developed Fluid Smoke Dynamics 4.1.14.
- robin00795 (https://github.com/robin00795/gta6-volumetric-drift-smoke) created the original GTA VI Volumetric Drift Smoke mod.
- The simulation draws on Volumetric Drift Smoke for Cyberpunk 2077.
- Proper added the camera fallback and standalone live settings panel.
- MinHook by Tsuda Kageyu. Full notice below.

MinHook - The Minimalistic API Hooking Library for x64/x86
Copyright (C) 2009-2017 Tsuda Kageyu.
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:

 1. Redistributions of source code must retain the above copyright
    notice, this list of conditions and the following disclaimer.
 2. Redistributions in binary form must reproduce the above copyright
    notice, this list of conditions and the following disclaimer in the
    documentation and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
"AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED
TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER
OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

================================================================================
Portions of this software are Copyright (c) 2008-2009, Vyacheslav Patkov.
================================================================================
Hacker Disassembler Engine 32 C
Copyright (c) 2008-2009, Vyacheslav Patkov.
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:

 1. Redistributions of source code must retain the above copyright
    notice, this list of conditions and the following disclaimer.
 2. Redistributions in binary form must reproduce the above copyright
    notice, this list of conditions and the following disclaimer in the
    documentation and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
"AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED
TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE REGENTS OR
CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

-------------------------------------------------------------------------------
Hacker Disassembler Engine 64 C
Copyright (c) 2008-2009, Vyacheslav Patkov.
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:

 1. Redistributions of source code must retain the above copyright
    notice, this list of conditions and the following disclaimer.
 2. Redistributions in binary form must reproduce the above copyright
    notice, this list of conditions and the following disclaimer in the
    documentation and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
"AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED
TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE REGENTS OR
CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
