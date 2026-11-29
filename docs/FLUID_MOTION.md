# Fluid motion

Native C++20/Win32/Direct2D animation behavior retained in v0.8.

## What changed

- The pill preserves its current spring position and velocity when an activity reverses or interrupts it. Opening has restrained overshoot; closing uses at least critical damping. Settings presets retain their stiffness/speed, with a damping floor for readable motion.
- Content opacity follows the actual shell height instead of restarting a fixed fade whenever the destination changes. Expanded text and controls enter with a small upward movement. Controls become actionable only near their final visible position.
- One artwork element moves/resizes between the compact media pill and 52-DIP expanded card. Pause dimming/contraction and track pulses remain, as do real Windows audio peaks and media commands.
- The timer satellite grows before its gap opens. Its ring and dot fade in continuously. The combined pill and bubble remain centered; the same geometry drives rendering, the OS region and input.
- Timer rings ease between real progress samples. Completion adds a short ring pulse without starting the next phase automatically.
- Charging grows its battery icon; mute/unmute fades and slides its icon. These still require real power/audio events, with startup suppression and no invented battery information.
- Notifications fade in and out with the shell. At most one bounded outgoing notice is retained in memory for the fade. Removed/preempted notices cannot receive actions; disabling/revoking access immediately clears this copy. No new notification persistence or network behavior.
- Reduced motion immediately applies destination geometry and content. Settled rendering continues to wait on messages; no polling render loop was added.

## Validation

Motion models test interruptions, centering, bounds and reduced motion. These do not establish measured display pacing. See BUILD_VERIFICATION.md for current automated results and pending Windows desktop checks. Use INSTALL.md for the public preview.
