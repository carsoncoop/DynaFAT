# DynaFAT UI Design Spec

Goal: a clean, minimal, modern flat UI. Dark, one accent color, no textures, gradients or skeuomorphism.
The main view shows only what a producer tweaks. Secondary settings sit in a small footer row in each section.
(Written without the reference screenshots. Adjust the palette and details once they're available.)

## 1. Window

- **Size:** 720 × 420 px.
- **Resizable:** no, the size is fixed.
- **Grid:** 8 px. Outer padding 16 px, gap between sections 8 px.
- **Header:** 44 px tall. **Section footer rows:** 28 px tall.

## 2. Color palette

| Role | Hex | Used for |
|---|---|---|
| Background | `#121214` | Window fill |
| Panel | `#1A1A1E` | Section cards (8 px corner radius) |
| Panel raised | `#222228` | Knob centers, pills, stepper |
| Divider / border | `#2A2A31` | 1 px card borders, knob track |
| Accent | `#8B7CFF` | Value arcs, active toggles, selection |
| Accent hover | `#A99FFF` | Hover state on accent elements |
| Accent dim | `#8B7CFF` at 18% alpha | Menu highlight, toggle-on background |
| Text primary | `#ECECEF` | Values, titles |
| Text secondary | `#8A8A94` | Knob labels, footer labels |
| Disabled | `#4A4A52` | Disabled text and arcs; a section that's off draws at 40% opacity |

## 3. Fonts

- **Typeface:** Inter, embedded through BinaryData (it's free under the OFL license). If it fails to load, fall back to the system sans-serif.
- **Text styles:**

| Style | Size | Weight | Notes |
|---|---|---|---|
| Plugin name | 14 px | Bold | `DYNAFAT`, letter spacing +2 |
| Section title | 11 px | Semibold | Uppercase, letter spacing +1.5 |
| Knob label | 10 px | Medium | Uppercase, secondary color |
| Value readout | 13 px | Medium | Primary color, tabular numbers |
| Footer / pills | 10 px | Medium | Uppercase |

## 4. Control styles

**Knob:** a flat arc ring.
- **Arc:** sweeps 270°, from −135° to +135°.
  - The track is 3 px with rounded caps, drawn in Divider.
  - The value arc is 3 px, drawn in Accent.
- **Center:** a flat filled circle in Panel raised, with a 2 px Accent tick showing the current value.
- **Sizes:** large knob 88 px, small knob 56 px.
- **Bipolar knobs** (Output, Master Out: −36 to +36 dB) draw their arc from 12 o'clock outward.

**Section on/off:** a 10 px power dot to the left of the section title.
- On: a filled Accent dot.
- Off: a hollow dot with a Disabled outline. The whole section then dims to 40% but stays editable.

**Algorithm selector:** a pill (`SOFT CLIP ▾`) in Panel raised that opens a styled popup menu.

**Routing:** a pill (`DIST → COMP`). Clicking it switches to the other order, since there are only two choices.

**Oversample:** a text toggle (`4× OS`). It's Accent when on and secondary text when off.

**Passes:** a compact stepper (`PASSES ‹ 1 ›`) for the values 1–4. Click the arrows, or drag vertically on the number.

**Threshold range:** one horizontal bar with two handles, Low and High. It replaces the two linked knobs. Dragging one handle into the other pushes it along, so Low can never be above High.

**Visualizer:** a small 120 × 32 output waveform in the header. One Accent line at 60% opacity on Panel, with no frame.

## 5. Layout

```
┌──────────────────────────────────────────────────────────────────────────┐
│ DYNAFAT          [ DIST → COMP ]          ∿∿∿∿∿∿∿∿∿ (wave)   MASTER ( ) │  header 44
├────────────────────────┬────────────────────────┬────────────────────────┤
│ ● DISTORTION [SOFT ▾]  │ ● MULTIBAND            │ ● DYNAMICS             │
│                        │                        │                        │
│        (  DRIVE  )     │   LOW ├──●━━━━━━●──┤ HIGH  │       ( DYNAMIX )      │
│         large          │   −12 dB      −6 dB    │         large          │
│                        │                        │                        │
│                        │       ( RATIO )        │                        │
│   ( THRESH ) ( MIX )   │  ( ATTACK ) ( RELEASE )│  ( ATTACK ) ( RELEASE )│
│                        │                        │                        │
├────────────────────────┼────────────────────────┼────────────────────────┤
│ OUTPUT ( ) ‹1› 4× OS   │ PASSES ‹ 1 ›           │                        │  footer 28
└────────────────────────┴────────────────────────┴────────────────────────┘
```

- **Columns:** three equal section cards, each about 224 px wide.
- **Large knob:** each card's main control (Drive, Ratio, DynaMix) is a large knob. Everything else uses small knobs.
- **Footer row:** each card's secondary settings sit in its footer.
- **Downsample mode:**
  - The Drive label changes to **CRUSH** and its readout shows samples.
  - THRESH is disabled and drawn in Disabled color.

## 6. Prominent vs. tucked away

**Main view (things producers tweak):**
- Every section's on/off dot.
- Algorithm, Drive/Crush, Thresh, Mix.
- Low/High threshold, Ratio, Attack, Release.
- DynaMix, Attack, Release.
- Routing, Master Out, and the visualizer.

**Footer (set once and leave):**
- Distortion: Output, Passes, Oversample.
- Compressor: Passes.

None of these are behind a menu or hidden drawer. They're just smaller and in secondary text.

## 7. Interaction

- **Drag:** vertical drag adjusts the value. Shift-drag is fine adjustment (one tenth the speed). The scroll wheel also adjusts it.
- **Value readout:** while you hover or drag, the knob's label is replaced in place by its value in Accent (for example `−6.0 dB`). It switches back to the label 600 ms after you release. There's no floating popup bubble.
- **Double-click:** resets the control to the parameter's default value. This works on knobs, both threshold handles and the steppers.
- **Hover:** accent elements brighten to Accent hover, and the pointer becomes a hand over pills and toggles.
- **Right-click:** turn off JUCE's built-in slider options menu (`setPopupMenuEnabled(false)`). Producers have no use for it.
- **Menus:** the algorithm popup uses Panel as its background and Accent dim for the highlighted row, and shows a checkmark next to the current choice.

## 8. Control checklist (from the audit)

Every parameter must appear, and every control must be connected through an APVTS attachment. Avoid code that writes parameters by hand.

| Section | Control | Parameter ID | Range / default | New location |
|---|---|---|---|---|
| Distortion | On/off | `distortionButton` | bool / on | Power dot |
| Distortion | Algorithm | `algButton` | Soft Clip, Hard Clip, Foldback, Downsample / Soft Clip | Title pill |
| Distortion | Drive (Crush) | `drive` | 0–36 dB / 0 | Large knob |
| Distortion | Thresh | `thresh` | −36–0 dB / 0 | Small knob (disabled in Downsample) |
| Distortion | Mix | `mix` | 0–100 % / 100 | Small knob |
| Distortion | Output | `output` | −36–+36 dB / 0 | Footer, small bipolar knob |
| Distortion | Passes | `distortionPasses` | 1–4 / 1 | Footer stepper |
| Distortion | Oversample | `oversampleButton` | bool / on | Footer `4× OS` toggle |
| Multiband | On/off | `compressorButton` | bool / on | Power dot |
| Multiband | Low thresh | `compThreshLow` | −36–0 dB / −12 | Range bar, left handle |
| Multiband | High thresh | `compThreshHigh` | −36–0 dB / −6 | Range bar, right handle |
| Multiband | Ratio | `compRatio` | 1–10 :1 / 3 | Large knob |
| Multiband | Attack | `compAttack` | 1–200 ms / 15 | Small knob |
| Multiband | Release | `compRelease` | 2–200 ms / 15 | Small knob |
| Multiband | Passes | `compressorPasses` | 1–4 / 1 | Footer stepper |
| Dynamics | On/off | `envelopeButton` | bool / on | Power dot |
| Dynamics | DynaMix | `envDynamix` | 0–100 % / 100 | Large knob |
| Dynamics | Attack | `envAttack` | 1–200 ms / 5 | Small knob |
| Dynamics | Release | `envRelease` | 1–200 ms / 5 | Small knob |
| Global | Routing | `routingButton` | Dist→Comp, Comp→Dist / Dist→Comp | Header pill |
| Global | Master Out | `masterGain` | −36–+36 dB / 0 | Header, small bipolar knob |
| Global | Visualizer | none | none | Header |

## 9. Implementation notes for later

- **LookAndFeel:** one custom `LookAndFeel_V4` subclass that overrides `drawRotarySlider`, `drawToggleButton`, `drawComboBox`, the popup-menu drawing and `drawLinearSlider` (for the range bar). All colors are defined in one place.
- **Algorithm and routing:** use a `ComboBox` with a `ComboBoxAttachment` for the algorithm. Routing should be bound to its parameter the same way. Today it never writes `routingButton`, so it isn't saved or automatable, and the processor's `routing` member is set directly.
- **Section on/off:** the processor should read the three on/off parameters in `processBlock`. Right now they only take effect through `onClick`, so a saved "off" state is ignored until you click the button.
- **Range bar:** a two-value slider needs a small custom attachment, because the stock `SliderAttachment` only binds one value.
- **Cleanup:** remove the unused `algBox`, `routingBox`, `algAttachment`, `routingAttachment` and the commented-out filter UI.

## Decisions taken in the first implementation

1. One accent color for the whole UI.
2. A range bar for the compressor thresholds.
3. The section is called "Multiband".
4. Fonts use the system sans-serif for now. To embed Inter, add the .ttf through `juce_add_binary_data` and change `DynaFonts::font()`.