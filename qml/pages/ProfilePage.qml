import QtQuick
import "../components"

Scroll {
    id: page
    readonly property var cur: Profiles.current || null
    readonly property bool has: cur !== null && !!cur.id
    readonly property string st: String(Profiles.packStatus || (has ? cur.packStatus : "") || "")
    readonly property bool built: st.toLowerCase() === "ready" || st.toLowerCase() === "built"
    readonly property bool building: st.toLowerCase().indexOf("building") === 0
    maxContentWidth: 940
    Card {
        visible: page.has
        title: page.has ? (page.cur.name || page.cur.id) : ""; subtitle: page.has ? [page.cur.author ? "By " + page.cur.author : "", page.cur.id].filter(function (s) { return s }).join("  \u00b7  ") : ""
        gap: 14
        headerRight: GlassSwitch { objectName: "set_profile"; checked: Profiles.enabled === true; onToggled: function (v) { Profiles.enabled = v } }
        Txt { text: page.has ? (page.cur.summary || "") : ""; visible: text !== ""; tone: "2"; width: parent.width; wrapMode: Text.WordWrap; lineHeight: 1.2 }
        Grid {
            id: fg
            width: parent.width; columns: width > 620 ? 3 : width > 380 ? 2 : 1; columnSpacing: 14; rowSpacing: 10; opacity: Profiles.enabled ? 1 : 0.45
            Repeater { model: page.has ? (page.cur.features || []) : []
                Row { id: fr; required property var modelData; spacing: 8; width: (fg.width - 14 * (fg.columns - 1)) / fg.columns
                    Icon { name: "check"; size: 17; color: Theme.accent }
                    Txt { text: typeof fr.modelData === "string" ? fr.modelData : (fr.modelData.title || fr.modelData.name || fr.modelData.text || ""); role: "label"; width: fr.width - 26; wrapMode: Text.WordWrap } } }
        }
    }
    Card {
        visible: page.has; title: "Pack"; subtitle: "Built on this computer from your own copy of the game"
        gap: 12
        headerRight: GlassButton { objectName: "btn_build_pack"; visible: page.has && page.cur.needsPack === true; text: page.building ? "Building" : page.built ? "Build again" : "Build pack"; icon: "loop"; busy: page.building; enabled: !page.building; kind: page.built || page.building ? "normal" : "primary"; onClicked: Profiles.buildPack() }
        ProgressLine { visible: page.building; width: parent.width; value: Profiles.packProgress !== undefined ? Profiles.packProgress : (page.has ? page.cur.packProgress || 0 : 0) }
        Txt { text: page.building ? (Profiles.packStage || "Reading your game") : page.built ? (page.has && page.cur.packInfo ? "Ready: " + page.cur.packInfo : "Ready") : page.st === "error" ? (Profiles.packStage || "The pack could not be built. Try again.") : page.has && page.cur.needsPack !== true ? "This profile needs no pack" : Ui.inGame ? "Not built yet" : "Start the game to build its pack"; tone: "2"; role: "label"; width: parent.width; wrapMode: Text.WordWrap }
        Column { width: parent.width
            Repeater { model: Profiles.packs || []
                SettingRow { id: pr; required property var modelData; title: modelData.name || modelData.id || ""; desc: modelData.current ? "In use" : (modelData.gameCode || "")
                    Txt { role: "label"; tone: "2"; text: [pr.modelData.count ? pr.modelData.count + " items" : "", pr.modelData.sizeMB ? Number(pr.modelData.sizeMB).toFixed(1) + " MB" : ""].filter(function (s) { return s }).join("  \u00b7  ") } } } }
    }
    Card {
        visible: !page.has
        EmptyState { icon: "profile"; anchors.horizontalCenter: parent.horizontalCenter; title: Ui.inGame ? "No profile for this game" : "No game running"
            text: Ui.inGame ? "The remaster settings still work. A profile adds models, fonts and fixes made for one game." : "A profile tunes Duolume for one game: controls, camera, models, fonts and fixes." }
    }
    Card {
        title: "Installed profiles"
        headerRight: GlassButton { objectName: "btn_profiles_folder"; icon: "folder"; text: "Open folder"; onClicked: Profiles.openFolder() }
        Repeater { id: inst; model: Profiles.list || []
            SettingRow { id: lr; required property var modelData; title: modelData.name || modelData.id || String(modelData); desc: [modelData.summary || "", modelData.author ? "By " + modelData.author : ""].filter(function (s) { return s }).join("  ")
                Chip { text: lr.modelData.id || ""; visible: text !== "" } } }
        Txt { visible: inst.count === 0; text: "No profiles are installed."; tone: "2"; role: "label" }
    }
    Item { width: 1; height: 8 }
}
