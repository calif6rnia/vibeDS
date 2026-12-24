# UI status
- 19:57 component library being written; API below (import "components" or "../components").
## Component API (final names)
- `Theme` singleton: colours `bg surface fill fillHover line ink ink2 ink3 accent accentInk accentSoft danger ok warm`, `dark`, `motion` (0 when reduced), radii `rWin 28 rCard 18 rCtl 12`, `sp(n)`=n*4, fonts `fontText fontDisplay`, `fmtTime(sec)`.
- `Txt{role:"display|title|heading|body|label|caption|mono"; tone:"ink|2|3|accent"}`; `Icon{name; size; color; filled}`
- `Glass{radius; tintStrength; depth 0..1 (blur); shadow; lens}` children go on top. Only for floating layers.
- `GlassButton{text; icon; kind:"primary|normal|quiet|danger"; busy; onClicked}` `IconButton{icon; tip; checked; onClicked}`
- `GlassSwitch{checked; onToggled(bool v)}` `GlassSlider{from;to;step;value;decimals;suffix;onMoved(real v)}`
- `Segmented{options:[{v,t,icon?}]; value; onPicked(var v)}` `TabStrip`, `Card{title;subtitle}` (Column inside)
- `SettingRow{title;desc;key;reason; <control>}`, shortcuts `SwitchRow/SliderRow/SegmentRow{key;title;desc;...}`
- `SearchField{text;placeholder}` `TextField{text;onAccepted}` `Sheet{title; open; closeSheet(); <content>; actions:[..]}` `ProgressLine{value;indeterminate}` `Scroll{<content column>}` `EmptyState{icon;title;text}` `Chip{text}`
- Any focusable control: `navigable:true`, `navAccept()`, optional `navAdjust(dir)->bool`; `Nav` singleton moves focus.
- 20:00 component library written, smoke test next
- 20:02 Main.qml + shell published, pages stubbed; main.cpp: root is a Window (visible:false), exposes openTab(id), launch(path), setOverlay(b), act(action,down,slot,save); hotkeys from Pad.handleKey/hotkey are performed in Main.qml
- 20:09 all pages written (Games Display Graphics Sound Controls Cheats Profile System), rendering + polishing
- 20:20 UI done and previewed with mocks (build-ui/*.png). Main.qml is visible:true. Not yet run against the real backend. Package must deploy QtQuick.Dialogs, QtQuick.Shapes and Qt.labs.folderlistmodel plugins (windeployqt --qmldir duolume/qml).
