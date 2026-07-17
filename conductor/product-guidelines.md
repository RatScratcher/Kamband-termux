# Product Guidelines - Kamband

These guidelines establish the aesthetic, tone, and user experience (UX) standards for Kamband. They ensure that new features respect the retro, terminal-focused heritage of the game while optimizing for mobile terminal players (Termux).

## 1. Visual & Aesthetic Principles
- **Classic ASCII Fallback:** The primary visual interface must remain pure ASCII, using standardized character mappings for monsters, items, and terrain.
- **Terminal Constraints:** Optimize all screens and interfaces for a minimum size of 80x24 characters.
- **Color Consistency:** Adhere strictly to the established color map (e.g., green for positive/nature, red for danger/combat, slate/blue for z-axis/depth indicators).
- **Smooth Termux Scrolling:** Terminal flushes (`Term_fresh()`) must be invoked cleanly without flashing or visual tearing.

## 2. Voice & Tone
- **Atmospheric & Immersive:** Interface text, monster descriptions, and environmental logs should use a classic, dark fantasy tone.
- **Conciseness is Key:** Message log alerts must be succinct to fit within the single-line message buffer at the top of the terminal screen.
- **Recipe & Alchemy Nomenclature:** Maintain mysterious yet logical naming patterns for scroll flavors, potion actions, and alchemical ingredients.

## 3. User Experience (UX) & Interaction
- **Keyboard-Centric Interface:** Every menu, inventory screen, and command action must be fully keyboard-navigable.
- **Action Confirmation:** Prompt for confirmation on high-risk actions (e.g., drinking unidentified potions, entering risky portals, or quitting).
- **Log Accessibility:** The player must be able to scroll through historical message logs easily via keyboard commands.
- **Responsive Feedback:** Keep input lag to zero. All heavy operations (e.g., cave generation, massive entity loops) must happen asynchronously or print instant feedback so the interface never freezes.
