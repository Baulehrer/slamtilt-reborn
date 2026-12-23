# X-Arcade / three-screen cabinet extension

The optional `SLAMTILT_CABINET_DMD=1` environment variable enables a separate
`Slamtilt Cabinet DMD` SDL window and removes the DMD allocation from the
playfield. All four tables show their whole height without scrolling. The compositor
places the DMD on the secondary screen; no fixed monitor IDs are built in.
The DMD renderer has VSync disabled so it cannot impose the secondary display's
60 Hz cadence on the 120 Hz playfield. It is borderless and non-focusable.

`SLAMTILT_CABINET_KEYBOARD=1` disables native gamepad action synthesis and lets
Batocera's per-ROM evmapy configuration own the X-Arcade mappings and hotkey
chords. Keyboard input remains enabled.
Neither variable is enabled by default. Simulation code and physics cadence
are unchanged.
