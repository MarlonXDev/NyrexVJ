#include "check.hpp"

#include "core/composition.hpp"
#include "core/edit_history.hpp"
#include "core/preset.hpp"
#include "core/resoport.hpp"
#include "render/asset_import.hpp"
#include "render/clip_library.hpp"
#include "render/resoport_import.hpp"
#include "scene3d/scene_pack.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>

namespace {

namespace fs = std::filesystem;
using namespace nvj::resoport;

const char* kFixture = R"xml(<?xml version='1.0' encoding='utf-8'?>
<!-- made for the test -->
<Composition name="Club &amp; Show &#228;&#x4E2D;" uniqueId="1" numDecks="3" numLayers="17" numColumns="33">
	<versionInfo name="Resolume Arena" majorVersion="7" minorVersion="22" microVersion="4" />
	<CompositionInfo name="Club" description="" width="1280" height="720">
		<DeckInfo name="Opener" id="1" closed="0" />
	</CompositionInfo>
	<TempoController name="TempoController">
		<Params name="Params">
			<ParamRange name="Tempo" T="DOUBLE" default="120" value="132.5" />
		</Params>
	</TempoController>
	<Layer name="Layer" layerIndex="0">
		<VideoTrack name="VideoTrack">
			<RenderPass name="RenderPassChain">
				<RenderPass name="Blur" type="BlurEffect" baseType="Effect" />
				<RenderPass name="Transform" type="TransformEffect" baseType="Effect" />
			</RenderPass>
			<ChoosableMixer name="Blend">
				<RenderPass name="Add" type="Add" baseType="Mixer">
					<Params name="Params"><ParamRange name="Opacity" T="DOUBLE" default="1" value="0.5" /></Params>
				</RenderPass>
			</ChoosableMixer>
			<ChoosableMixer name="Transition"><RenderPass name="Alpha" type="Alpha" baseType="Mixer" /></ChoosableMixer>
		</VideoTrack>
	</Layer>
	<Layer name="Layer" layerIndex="1">
		<VideoTrack name="VideoTrack">
			<ChoosableMixer name="Blend"><RenderPass name="Alpha" type="Alpha" baseType="Mixer" /></ChoosableMixer>
		</VideoTrack>
	</Layer>
	<Layer name="Layer" layerIndex="2">
		<VideoTrack name="VideoTrack">
			<ChoosableMixer name="Blend"><RenderPass name="Soft Light" type="Soft Light" baseType="Mixer" /></ChoosableMixer>
		</VideoTrack>
	</Layer>
	<Layer name="Layer" layerIndex="3">
		<VideoTrack name="VideoTrack">
			<ChoosableMixer name="Blend"><RenderPass name="Plasma Mix" type="PlasmaMix" baseType="Mixer" /></ChoosableMixer>
		</VideoTrack>
	</Layer>
	<Layer name="Layer" layerIndex="16">
		<VideoTrack name="VideoTrack">
			<ChoosableMixer name="Blend"><RenderPass name="Alpha" type="Alpha" baseType="Mixer" /></ChoosableMixer>
		</VideoTrack>
	</Layer>
	<Deck name="Deck" uniqueId="10">
		<Params name="Params"><Param name="Name" T="STRING" value="Opener" /></Params>
		<Column columnIndex="0" />
		<Clip name="Clip" layerIndex="0" columnIndex="0">
			<PreloadData><VideoFile value="C:\Media\Loops\Tunnel.MP4" /></PreloadData>
			<Params name="Params"><Param name="Name" T="STRING" value="Tunnel" /></Params>
			<VideoTrack name="VideoTrack"><PrimarySource><VideoSource name="VideoSource" type="VideoFormatReaderSource" fileName="C:\Media\Loops\Tunnel.MP4" /></PrimarySource></VideoTrack>
		</Clip>
		<Clip name="Clip" layerIndex="1" columnIndex="2">
			<Params name="Params"><Param name="Name" T="STRING" value="Logo" /></Params>
			<VideoTrack name="VideoTrack"><PrimarySource><VideoSource type="VideoFormatReaderSource" fileName="/Users/dj/Pictures/logo.png" /></PrimarySource></VideoTrack>
		</Clip>
		<Clip name="Clip" layerIndex="2" columnIndex="1">
			<VideoTrack name="VideoTrack"><PrimarySource><VideoSource type="GeneratorVideoSource" /></PrimarySource></VideoTrack>
		</Clip>
		<Clip name="Clip" layerIndex="3" columnIndex="3">
			<VideoTrack name="VideoTrack"><PrimarySource><VideoSource type="CompositionRouterVideoSource" /></PrimarySource></VideoTrack>
		</Clip>
		<Clip name="Clip" layerIndex="0" columnIndex="4">
			<VideoTrack name="VideoTrack"><PrimarySource><VideoSource type="VideoFormatReaderSource" fileName="D:\gone\vanished.mov" /></PrimarySource></VideoTrack>
		</Clip>
		<Clip name="Clip" layerIndex="0" columnIndex="5">
			<VideoTrack name="VideoTrack"><PrimarySource><VideoSource type="VideoFormatReaderSource" fileName="D:\media\clip.dxv" /></PrimarySource></VideoTrack>
		</Clip>
		<Clip name="Clip" layerIndex="0" columnIndex="32">
			<VideoTrack name="VideoTrack"><PrimarySource><VideoSource type="VideoFormatReaderSource" fileName="C:\Media\Loops\Tunnel.MP4" /></PrimarySource></VideoTrack>
		</Clip>
		<Clip name="Clip" layerIndex="16" columnIndex="0">
			<VideoTrack name="VideoTrack"><PrimarySource><VideoSource type="VideoFormatReaderSource" fileName="C:\Media\Loops\Tunnel.MP4" /></PrimarySource></VideoTrack>
		</Clip>
		<Clip name="Clip" layerIndex="1" columnIndex="7">
			<VideoTrack name="VideoTrack"><PrimarySource /></VideoTrack>
		</Clip>
	</Deck>
	<Deck name="Deck" uniqueId="11">
		<Params name="Params"><Param name="Name" T="STRING" value="Second" /></Params>
	</Deck>
	<Deck name="Deck" uniqueId="12">
		<Params name="Params"><Param name="Name" T="STRING" value="Late" /></Params>
		<Clip name="Clip" layerIndex="3" columnIndex="7">
			<VideoTrack name="VideoTrack"><PrimarySource><VideoSource type="VideoFormatReaderSource" fileName="C:\Media\extra.mp4" /></PrimarySource></VideoTrack>
		</Clip>
	</Deck>
</Composition>
)xml";

fs::path scratch(const std::string& name) {
    const fs::path path = fs::temp_directory_path() / name;
    std::error_code ec;
    fs::remove_all(path, ec);
    fs::create_directories(path, ec);
    return path;
}

void touch(const fs::path& file) {
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    std::ofstream out(file, std::ios::binary);
    out << "x";
}

std::string pathToUtf8Name(const std::string& path) {
    const size_t cut = path.find_last_of("/\\");
    return cut == std::string::npos ? path : path.substr(cut + 1);
}

std::string text(const fs::path& path) {
    return std::string(reinterpret_cast<const char*>(path.u8string().c_str()));
}

void testXml() {
    XmlDocument xml;
    std::string error;
    CHECK(parseXml("<a x='1' y=\"two &amp; &lt;3\"><b/><c>text</c></a>", xml, error));
    CHECK(xml.nodes.size() == 3 && xml.nodes[0].tag == "a" && xml.nodes[0].children.size() == 2);
    CHECK(xml.nodes[0].attribute("y") && *xml.nodes[0].attribute("y") == "two & <3");
    CHECK(xml.nodes[0].attribute("missing") == nullptr);
    CHECK(xml.nodes[1].parent == 0 && xml.nodes[2].parent == 0);

    CHECK(parseXml("\xEF\xBB\xBF<?xml version='1.0'?><!DOCTYPE a><a><![CDATA[ <not> ]]></a>", xml, error));
    CHECK(xml.nodes.size() == 1);
    CHECK(parseXml("<a v='&#65;&#x42;&#xE4;&bogus;&'/>", xml, error));
    CHECK(*xml.nodes[0].attribute("v") == "AB\xC3\xA4&bogus;&");
    CHECK(parseXml("<a v='&#0;&#xD800;&#x110000;'/>", xml, error));
    CHECK(*xml.nodes[0].attribute("v") == "???");
    CHECK(parseXml("<a k='1' k='2'/>", xml, error) && *xml.nodes[0].attribute("k") == "1");

    const char* broken[] = {
        "",
        "   ",
        "text only",
        "<a>",
        "<a></b>",
        "<a><b></a></b>",
        "</a>",
        "<a x=1/>",
        "<a x='1/>",
        "<a x/>",
        "<a><",
        "<a b='1' c",
        "<a/><b/>",
        "<!DOCTYPE a [<!ENTITY x 'y'>]><a/>",
        "<a><!-- never closed </a>",
        "<a><![CDATA[ never closed </a>",
        "<?xml never closed <a/>",
        "<!ELEMENT a>",
        "<1a/>",
        "<a></a ",
        "\xFF\xFE<\0a\0/\0>\0",
    };
    for (const char* item : broken) {
        CHECK(!parseXml(std::string(item, std::char_traits<char>::length(item)), xml, error));
        CHECK(!error.empty());
        CHECK(xml.nodes.empty());
    }

    std::string deep;
    for (int i = 0; i < kMaxDepth + 5; ++i) {
        deep += "<a>";
    }
    CHECK(!parseXml(deep, xml, error));
    std::string allowed;
    for (int i = 0; i < kMaxDepth; ++i) {
        allowed += "<a>";
    }
    for (int i = 0; i < kMaxDepth; ++i) {
        allowed += "</a>";
    }
    CHECK(parseXml(allowed, xml, error));

    std::string wide = "<a";
    for (int i = 0; i < static_cast<int>(kMaxAttributes) + 1; ++i) {
        wide += " k" + std::to_string(i) + "='v'";
    }
    wide += "/>";
    CHECK(!parseXml(wide, xml, error));

    std::string longValue = "<a v='" + std::string(kMaxValueLength + 10, 'x') + "' w='ok'/>";
    CHECK(parseXml(longValue, xml, error));
    CHECK(xml.nodes[0].attribute("v")->empty() && *xml.nodes[0].attribute("w") == "ok");
}

void testRobustness() {
    const std::string fixture(kFixture);
    Document doc;
    std::string error;
    CHECK(parseDocument(fixture, doc, error));
    for (size_t length = 0; length < fixture.size(); length += 3) {
        Document cut;
        std::string cutError;
        parseDocument(fixture.substr(0, length), cut, cutError);
    }
    uint32_t state = 12345;
    int accepted = 0;
    for (int round = 0; round < 3000; ++round) {
        std::string mutated = fixture;
        for (int k = 0; k < 4; ++k) {
            state = state * 1664525u + 1013904223u;
            const size_t at = (state >> 8) % mutated.size();
            state = state * 1664525u + 1013904223u;
            mutated[at] = static_cast<char>(state >> 16);
        }
        Document other;
        std::string otherError;
        if (parseDocument(mutated, other, otherError)) {
            ++accepted;
        }
    }
    CHECK(accepted > 0);
}

void testDocument() {
    Document doc;
    std::string error;
    CHECK(!parseDocument("<Other/>", doc, error) && !error.empty());
    CHECK(!parseDocument("<Composition", doc, error));

    CHECK(parseDocument(kFixture, doc, error));
    CHECK(doc.name == "Club & Show \xC3\xA4\xE4\xB8\xAD");
    CHECK(doc.application == "Resolume Arena" && doc.versionMajor == 7 && doc.versionMinor == 22);
    CHECK(doc.width == 1280 && doc.height == 720);
    CHECK(doc.declaredDecks == 3 && doc.declaredLayers == 17 && doc.declaredColumns == 33);
    CHECK(doc.bpm == 132.5f);
    CHECK(doc.effectPasses == 1);
    CHECK(doc.layers.size() == 5);
    CHECK(doc.layers[0].blend == "Add" && doc.layers[0].opacity == 0.5f);
    CHECK(doc.layers[1].blend == "Alpha" && doc.layers[1].opacity == 1.0f);
    CHECK(doc.layers[2].blend == "Soft Light");
    CHECK(doc.decks.size() == 3 && doc.decks[0].name == "Opener" && doc.decks[1].name == "Second" && doc.decks[2].name == "Late");
    CHECK(doc.clips.size() == 9);
    CHECK(doc.clips[0].source == SourceKind::Media && doc.clips[0].path == "C:\\Media\\Loops\\Tunnel.MP4" && doc.clips[0].name == "Tunnel");
    CHECK(doc.clips[0].deck == 0 && doc.clips[0].layer == 0 && doc.clips[0].column == 0);
    CHECK(doc.clips[1].path == "/Users/dj/Pictures/logo.png" && doc.clips[1].layer == 1 && doc.clips[1].column == 2);
    CHECK(doc.clips[2].source == SourceKind::Generator);
    CHECK(doc.clips[3].source == SourceKind::Router);
    CHECK(doc.clips.back().deck == 2);

    CHECK(parseDocument("<Composition><Layer><VideoTrack><ChoosableMixer name='Blend'><RenderPass type='Add'><Params><ParamRange name='Opacity' value='7'/></Params></RenderPass></ChoosableMixer></VideoTrack></Layer></Composition>", doc, error));
    CHECK(doc.layers.size() == 1 && doc.layers[0].opacity == 1.0f && doc.layers[0].blend == "Add");
    CHECK(parseDocument("<Composition><Layer><VideoTrack><ChoosableMixer name='Blend'><RenderPass type='Add'><Params><ParamRange name='Opacity' value='nan'/></Params></RenderPass></ChoosableMixer></VideoTrack></Layer></Composition>", doc, error));
    CHECK(doc.layers[0].opacity == 1.0f);
    CHECK(parseDocument("<Composition><TempoController><Params><Param name='BPM' value='9999'/></Params></TempoController></Composition>", doc, error));
    CHECK(doc.bpm == 0.0f);

    Document missing;
    CHECK(!loadDocument((fs::temp_directory_path() / "resoport_no_such_file.avc").string(), missing, error));
    const fs::path dir = scratch("resoport_load");
    {
        std::ofstream out(dir / "show.avc", std::ios::binary);
        out << kFixture;
    }
    CHECK(loadDocument(text(dir / "show.avc"), missing, error) && missing.clips.size() == 9);
    {
        std::ofstream out(dir / "bad.avc", std::ios::binary);
        out << "not xml at all";
    }
    CHECK(!loadDocument(text(dir / "bad.avc"), missing, error));
}

void testBlendNames() {
    bool known = false;
    CHECK(blendModeFor("Alpha", known) == nvj::BlendNormal && known);
    CHECK(blendModeFor("", known) == nvj::BlendNormal && known);
    CHECK(blendModeFor("Add", known) == nvj::BlendAdd && known);
    CHECK(blendModeFor("soft light", known) == nvj::BlendSoftLight && known);
    CHECK(blendModeFor("Soft_Light", known) == nvj::BlendSoftLight && known);
    CHECK(blendModeFor("HardLight", known) == nvj::BlendHardLight && known);
    CHECK(blendModeFor("Color Dodge", known) == nvj::BlendColorDodge && known);
    CHECK(blendModeFor("Linear Burn", known) == nvj::BlendLinearBurn && known);
    CHECK(blendModeFor("Multiply", known) == nvj::BlendMultiply && known);
    CHECK(blendModeFor("Plasma Mix", known) == nvj::BlendNormal && !known);
}

void testFinder() {
    const fs::path root = scratch("resoport_media");
    touch(root / "show.avc");
    touch(root / "Tunnel.mp4");
    touch(root / "assets" / "deep" / "Logo.PNG");
    touch(root / "notes.txt");
    const fs::path extra = scratch("resoport_extra");
    touch(extra / "far" / "extra.mp4");
    touch(extra / "direct.mov");

    MediaFinder finder(text(root / "show.avc"), {text(extra)});
    CHECK(finder.find("C:\\Media\\Loops\\tunnel.mp4") == text(root / "Tunnel.mp4"));
    CHECK(finder.find("C:\\Media\\Loops\\Tunnel.mp4") == text(root / "Tunnel.mp4"));
    CHECK(finder.find("/Users/dj/Pictures/logo.png") == text(root / "assets" / "deep" / "Logo.PNG"));
    CHECK(finder.find("C:\\Media\\extra.mp4") == text(extra / "far" / "extra.mp4"));
    CHECK(finder.find(text(extra / "direct.mov")) == text(extra / "direct.mov"));
    CHECK(finder.find("assets/deep/Logo.PNG") == text(root / "assets" / "deep" / "Logo.PNG"));
    CHECK(finder.find("../secret.mp4").empty());
    CHECK(finder.find("nothing.mp4").empty());
    CHECK(finder.find("").empty());
    CHECK(finder.find("C:\\Media\\").empty());
    CHECK(finder.find("notes.txt").empty());
    CHECK(finder.find("file://" + text(root / "Tunnel.mp4")) == text(root / "Tunnel.mp4"));

    MediaFinder withoutExtra(text(root / "show.avc"), {});
    CHECK(withoutExtra.find("C:\\Media\\extra.mp4").empty());
    MediaFinder noRoots("", {"/definitely/not/here"});
    CHECK(noRoots.find("anything.mp4").empty());
}

void testBuild() {
    const fs::path root = scratch("resoport_build");
    touch(root / "show.avc");
    touch(root / "Tunnel.mp4");
    touch(root / "logo.png");
    touch(root / "extra.mp4");

    Document doc;
    std::string error;
    CHECK(parseDocument(kFixture, doc, error));
    MediaFinder finder(text(root / "show.avc"), {});
    const std::vector<ResolvedClip> resolved = resolveClips(doc, finder);
    CHECK(resolved.size() == doc.clips.size());
    CHECK(resolved[0].file == text(root / "Tunnel.mp4") && !resolved[0].missing);
    CHECK(resolved[1].file == text(root / "logo.png"));
    CHECK(resolved[2].file.empty() && !resolved[2].missing && !resolved[2].unsupported);
    CHECK(resolved[4].missing);
    CHECK(resolved[5].unsupported && !resolved[5].missing);

    int calls = 0;
    nvj::resoport::Report report;
    const nvj::Composition comp = buildComposition(doc, resolved, [&](const std::string& file) {
        ++calls;
        if (file == text(root / "Tunnel.mp4")) {
            return 5;
        }
        if (file == text(root / "logo.png")) {
            return 6;
        }
        if (file == text(root / "extra.mp4")) {
            return 7;
        }
        return -1;
    }, report);

    CHECK(comp.name == "Club & Show \xC3\xA4\xE4\xB8\xAD");
    CHECK(comp.bpm == 132.5f && report.tempoTaken);
    CHECK(comp.resolution == nvj::resolutionIndexFor(1280, 720) && report.resolutionMatched);
    CHECK(comp.activeDeck == 0);
    CHECK(comp.deckUsed[0] && comp.deckUsed[1] && comp.deckUsed[2] && !comp.deckUsed[3]);
    CHECK(comp.deckNames[0] == "Opener" && comp.deckNames[2] == "Late");
    CHECK(comp.layers[0].cells[0] == 5 && comp.layers[1].cells[2] == 6);
    CHECK(comp.layers[0].blend == nvj::BlendAdd && comp.layers[0].opacity == 0.5f);
    CHECK(comp.layers[1].blend == nvj::BlendNormal && comp.layers[1].opacity == 1.0f);
    CHECK(comp.layers[2].blend == nvj::BlendSoftLight);
    CHECK(comp.layers[3].blend == nvj::BlendNormal);
    CHECK(comp.decks[2].layers[3].cells[7] == 7);
    CHECK(comp.decks[2].layers[0].blend == nvj::BlendAdd);

    CHECK(report.clipsImported == 3);
    CHECK(report.clipsMissing == 1 && report.missing.size() == 1 && report.missing[0] == "vanished.mov");
    CHECK(report.clipsUnsupported == 1 && report.unsupported.size() == 1 && report.unsupported[0] == "clip.dxv");
    CHECK(report.clipsGenerator == 1 && report.clipsRouter == 1 && report.clipsOther == 0);
    CHECK(report.clipsSkippedPosition == 2);
    CHECK(report.layersSkipped == 1 && report.decksSkipped == 0 && report.decksImported == 3 && report.decksEmpty == 1 && report.columnsSkipped == 1);
    CHECK(report.effectPasses == 1);
    CHECK(report.layerBlendsMapped == 3 && report.unknownBlends.size() == 1 && report.unknownBlends[0] == "PlasmaMix");
    CHECK(calls == 3);

    nvj::resoport::Report refused;
    const nvj::Composition none = buildComposition(doc, resolved, [](const std::string&) { return -1; }, refused);
    CHECK(refused.clipsImported == 0 && refused.clipsMissing == 4);
    CHECK(none.deckUsed[0] && none.deckUsed[2] && refused.decksEmpty == 3);
    CHECK(none.layers[0].cells[0] == -1);

    Document empty;
    CHECK(parseDocument("<Composition/>", empty, error));
    nvj::resoport::Report emptyReport;
    const nvj::Composition blank = buildComposition(empty, {}, [](const std::string&) { return 1; }, emptyReport);
    CHECK(blank.name == "Resolume composition" && blank.activeDeck == 0 && !emptyReport.tempoTaken);
    CHECK(blank.resolution == nvj::kDefaultResolution && !emptyReport.resolutionMatched);

    Document large = doc;
    large.width = 5120;
    large.height = 2880;
    large.declaredDecks = nvj::kDeckCount + 3;
    large.declaredLayers = 21;
    nvj::resoport::Report largeReport;
    const nvj::Composition fitted = buildComposition(large, resolved, [](const std::string&) { return 2; }, largeReport);
    CHECK(largeReport.resolutionMatched && nvj::pictureSizeOf(fitted.resolution) == (nvj::PictureSize{5120, 2880}));
    CHECK(largeReport.decksSkipped == 3 && largeReport.layersSkipped == 5);

    Document portrait = doc;
    portrait.width = 1080;
    portrait.height = 1920;
    nvj::resoport::Report portraitReport;
    CHECK(nvj::pictureSizeOf(buildComposition(portrait, resolved, [](const std::string&) { return 2; }, portraitReport).resolution) == (nvj::PictureSize{1080, 1920}) && portraitReport.resolutionMatched);
    portrait.width = 40000;
    CHECK(buildComposition(portrait, resolved, [](const std::string&) { return 2; }, portraitReport).resolution == nvj::kDefaultResolution && !portraitReport.resolutionMatched);

    Document fourK = doc;
    fourK.width = 3840;
    fourK.height = 2160;
    nvj::resoport::Report fourKReport;
    const nvj::Composition fourKComp = buildComposition(fourK, resolved, [](const std::string&) { return 2; }, fourKReport);
    CHECK(fourKReport.resolutionMatched && fourKComp.resolution == nvj::resolutionIndexFor(3840, 2160) && nvj::kResolutions[static_cast<size_t>(fourKComp.resolution)].width == 3840);
}

void writeFile(const fs::path& file, const std::string& content) {
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    std::ofstream out(file, std::ios::binary);
    out << content;
}

const PathSummary* findPath(const Document& doc, const std::string& path) {
    for (const PathSummary& item : doc.inventory.unread) {
        if (item.path == path) {
            return &item;
        }
    }
    return nullptr;
}

const Classification* findClass(const std::vector<Classification>& list, const std::string& object, Fidelity fidelity) {
    for (const Classification& item : list) {
        if (item.object == object && item.fidelity == fidelity) {
            return &item;
        }
    }
    return nullptr;
}

void testInventory() {
    Document doc;
    std::string error;
    CHECK(parseDocument(kFixture, doc, error));
    XmlDocument xml;
    CHECK(parseXml(kFixture, xml, error));
    const Inventory& inv = doc.inventory;
    CHECK(inv.nodes == xml.nodes.size());
    CHECK(inv.readNodes + inv.unreadNodes == inv.nodes);
    CHECK(inv.readNodes > 0 && inv.unreadNodes > 0);
    CHECK(doc.versionMicro == 4);

    CHECK(findPath(doc, "Composition/Layer") == nullptr);
    CHECK(findPath(doc, "Composition/Deck") == nullptr);
    CHECK(findPath(doc, "Composition/versionInfo") == nullptr);
    CHECK(findPath(doc, "Composition/CompositionInfo") == nullptr);

    const PathSummary* deckInfo = findPath(doc, "Composition/CompositionInfo/DeckInfo");
    CHECK(deckInfo && deckInfo->count == 1);
    CHECK(deckInfo && deckInfo->samples.size() == 1 && deckInfo->samples[0].find("name=\"Opener\"") != std::string::npos);
    CHECK(deckInfo && std::find(deckInfo->attributes.begin(), deckInfo->attributes.end(), "closed") != deckInfo->attributes.end());
    const PathSummary* passes = findPath(doc, "Composition/Layer/VideoTrack/RenderPass/RenderPass");
    CHECK(passes && passes->count == 2);
    const PathSummary* transition = findPath(doc, "Composition/Layer/VideoTrack/ChoosableMixer");
    CHECK(transition && transition->count == 1);
    const PathSummary* column = findPath(doc, "Composition/Deck/Column");
    CHECK(column && column->count == 1);
    const PathSummary* preload = findPath(doc, "Composition/Deck/Clip/PreloadData/VideoFile");
    CHECK(preload && preload->count == 1);
    CHECK(inv.unreadPaths >= inv.unread.size());
    CHECK(!inv.pathsCapped);
    for (size_t i = 1; i < inv.unread.size(); ++i) {
        CHECK(inv.unread[i - 1].count >= inv.unread[i].count);
    }

    CHECK(inv.effectsTotal == 1 && inv.transformsTotal == 1 && inv.effects.size() == 2);
    CHECK(inv.effects[0].name == "Blur" && inv.effects[0].type == "BlurEffect" && inv.effects[0].layer == 0 && inv.effects[0].deck == -1 && inv.effects[0].column == -1);
    CHECK(inv.effects[1].type == "TransformEffect");
    CHECK(inv.sourceTypes.size() == 3);
    int media = 0;
    for (const auto& item : inv.sourceTypes) {
        media += item.first == "VideoFormatReaderSource" ? item.second : 0;
    }
    CHECK(media == 7);

    Document clipEffects;
    CHECK(parseDocument(
        "<Composition><Deck><Clip layerIndex='1' columnIndex='3'><VideoTrack><RenderPass name='Chain'>"
        "<RenderPass name='Glow' type='GlowEffect' baseType='Effect'><Params><ParamRange name='Amount' value='0.25'/><Param name='Mode' value='Soft'/></Params></RenderPass>"
        "</RenderPass></VideoTrack></Clip></Deck><Deck><Clip layerIndex='0' columnIndex='0'><VideoTrack><RenderPass name='Chain'>"
        "<RenderPass name='Edge' type='EdgeEffect' baseType='Effect'/></RenderPass></VideoTrack></Clip></Deck></Composition>", clipEffects, error));
    CHECK(clipEffects.inventory.effects.size() == 2);
    CHECK(clipEffects.inventory.effects[0].deck == 0 && clipEffects.inventory.effects[0].layer == 1 && clipEffects.inventory.effects[0].column == 3);
    CHECK(clipEffects.inventory.effects[0].parameters.size() == 2 && clipEffects.inventory.effects[0].parameters[0].first == "Amount" && clipEffects.inventory.effects[0].parameters[0].second == "0.25");
    CHECK(clipEffects.inventory.effects[1].deck == 1 && clipEffects.inventory.effects[1].column == 0);

    std::string crowded = "<Composition>";
    for (int i = 0; i < 700; ++i) {
        crowded += "<RenderPass name='e" + std::to_string(i) + "' type='T' baseType='Effect'/>";
    }
    crowded += "</Composition>";
    Document many;
    CHECK(parseDocument(crowded, many, error));
    CHECK(many.inventory.effectsTotal == 700 && many.inventory.effects.size() == kMaxEffectEntries);

    std::string tags = "<Composition>";
    for (int i = 0; i < 6000; ++i) {
        tags += "<Tag" + std::to_string(i) + " a='1'/>";
    }
    tags += "</Composition>";
    Document spread;
    CHECK(parseDocument(tags, spread, error));
    CHECK(spread.inventory.pathsCapped && spread.inventory.unread.size() <= kMaxInventoryPaths);
    CHECK(spread.inventory.unreadNodes == 6000);

    std::string longValue = "<Composition><Odd name='" + std::string(5000, 'x') + "' other='\x01\x02ok'/></Composition>";
    Document longDoc;
    CHECK(parseDocument(longValue, longDoc, error));
    const PathSummary* odd = findPath(longDoc, "Composition/Odd");
    CHECK(odd && !odd->samples.empty() && odd->samples[0].size() <= kMaxSampleLength + 3);
    CHECK(odd && odd->samples[0].find('\x01') == std::string::npos);
}

void testCellsAndClasses() {
    const fs::path root = scratch("resoport_cells");
    touch(root / "show.avc");
    touch(root / "Tunnel.mp4");
    touch(root / "logo.png");
    touch(root / "extra.mp4");

    Document doc;
    std::string error;
    CHECK(parseDocument(kFixture, doc, error));
    MediaFinder finder(text(root / "show.avc"), {});
    const std::vector<ResolvedClip> resolved = resolveClips(doc, finder);
    Report report;
    buildComposition(doc, resolved, [](const std::string&) { return 3; }, report);

    CHECK(report.cellsTotal == 9 && report.cells.size() == 9);
    int counts[7] = {};
    for (const CellResult& cell : report.cells) {
        ++counts[static_cast<int>(cell.state)];
    }
    CHECK(counts[static_cast<int>(CellState::Imported)] == 3);
    CHECK(counts[static_cast<int>(CellState::Missing)] == 1);
    CHECK(counts[static_cast<int>(CellState::Unsupported)] == 1);
    CHECK(counts[static_cast<int>(CellState::Generator)] == 1);
    CHECK(counts[static_cast<int>(CellState::Router)] == 1);
    CHECK(counts[static_cast<int>(CellState::Outside)] == 2);
    CHECK(report.cells[0].deck == 0 && report.cells[0].layer == 0 && report.cells[0].column == 0 && report.cells[0].state == CellState::Imported);
    CHECK(report.cells[0].name == "Tunnel" && report.cells[0].recordedPath == "C:\\Media\\Loops\\Tunnel.MP4" && report.cells[0].file == text(root / "Tunnel.mp4"));
    CHECK(std::string(cellStateName(CellState::Missing)) == "media not found");

    const std::vector<Classification> classes = classify(doc, report);
    const Classification* media = findClass(classes, "media clips", Fidelity::Exact);
    CHECK(media && media->count == 3);
    CHECK(findClass(classes, "media clips", Fidelity::NotSupported) != nullptr);
    const Classification* effects = findClass(classes, "effects", Fidelity::NotSupported);
    CHECK(effects && effects->count == 1 && !effects->reason.empty());
    CHECK(findClass(classes, "picture size", Fidelity::Exact) != nullptr);
    CHECK(findClass(classes, "tempo", Fidelity::Exact) != nullptr);
    const Classification* blends = findClass(classes, "layer blend mode", Fidelity::Approximate);
    CHECK(blends && blends->count == 1);
    CHECK(findClass(classes, "layer blend mode", Fidelity::Exact) != nullptr);
    CHECK(findClass(classes, "layers", Fidelity::NotSupported) != nullptr);
    CHECK(findClass(classes, "other content of the file", Fidelity::NotSupported) != nullptr);
    for (const Classification& item : classes) {
        CHECK(item.count > 0);
        CHECK(item.fidelity == Fidelity::Exact || !item.reason.empty());
    }
    CHECK(std::string(fidelityName(Fidelity::Approximate)) == "approximate");

    Document sized = doc;
    sized.width = 5120;
    sized.height = 2880;
    Report sizedReport;
    buildComposition(sized, resolved, [](const std::string&) { return 3; }, sizedReport);
    CHECK(findClass(classify(sized, sizedReport), "picture size", Fidelity::Exact) != nullptr);
    sized.width = 40000;
    Report hugeReport;
    buildComposition(sized, resolved, [](const std::string&) { return 3; }, hugeReport);
    CHECK(findClass(classify(sized, hugeReport), "picture size", Fidelity::Approximate) != nullptr);

    Document empty;
    CHECK(parseDocument("<Composition/>", empty, error));
    Report emptyReport;
    buildComposition(empty, {}, [](const std::string&) { return 1; }, emptyReport);
    const std::vector<Classification> emptyClasses = classify(empty, emptyReport);
    CHECK(findClass(emptyClasses, "tempo", Fidelity::NotSupported) != nullptr);
    CHECK(findClass(emptyClasses, "media clips", Fidelity::Exact) == nullptr);
}

void testLinksAreNotMedia() {
    const fs::path root = scratch("resoport_links");
    touch(root / "show.avc");
    writeFile(root / "real.mp4", "real media");
    writeFile(root / "other" / "secret.txt", "private");
    std::error_code ec;
    fs::create_symlink(root / "real.mp4", root / "alias.mp4", ec);
    if (ec) {
        std::fprintf(stderr, "symbolic links cannot be created here, the link checks are skipped\n");
        return;
    }
    fs::create_symlink(root / "other" / "secret.txt", root / "other" / "photo.png", ec);
    fs::create_directory_symlink(root / "other", root / "folder_link", ec);

    MediaFinder finder(text(root / "show.avc"), {});
    CHECK(finder.find("alias.mp4").empty());
    CHECK(finder.find("C:\\Media\\alias.mp4").empty());
    CHECK(finder.find(text(root / "alias.mp4")).empty());
    CHECK(finder.find("photo.png").empty());
    CHECK(finder.find("real.mp4") == text(root / "real.mp4"));
    CHECK(finder.linksSkipped() >= 3);

    Document doc;
    std::string error;
    CHECK(parseDocument("<Composition><Deck><Clip layerIndex='0' columnIndex='0'><VideoTrack><PrimarySource><VideoSource type='VideoFormatReaderSource' fileName='alias.mp4'/></PrimarySource></VideoTrack></Clip></Deck></Composition>", doc, error));
    MediaFinder second(text(root / "show.avc"), {});
    const std::vector<ResolvedClip> resolved = resolveClips(doc, second);
    CHECK(resolved.size() == 1 && resolved[0].missing && resolved[0].file.empty());
}

void testDedupe() {
    const fs::path root = scratch("resoport_dedupe");
    writeFile(root / "a.mp4", "same");
    writeFile(root / "b.mp4", "same");
    writeFile(root / "sub" / "c.mov", "same");
    writeFile(root / "d.mp4", "sam3");
    writeFile(root / "e.png", "longer");
    writeFile(root / "empty1.mp4", "");
    writeFile(root / "empty2.mp4", "");
    const std::vector<std::string> files = {text(root / "b.mp4"), text(root / "a.mp4"), text(root / "sub" / "c.mov"), text(root / "d.mp4"), text(root / "e.png"), text(root / "empty1.mp4"), text(root / "empty2.mp4"), text(root / "a.mp4"), text(root / "gone.mp4")};
    const DedupeResult result = dedupeByContent(files);
    CHECK(result.merged == 2 && result.bytesSaved == 8);
    CHECK(result.unreadable == 1);
    CHECK(result.canonical.at(text(root / "a.mp4")) == text(root / "a.mp4"));
    CHECK(result.canonical.at(text(root / "b.mp4")) == text(root / "a.mp4"));
    CHECK(result.canonical.at(text(root / "sub" / "c.mov")) == text(root / "a.mp4"));
    CHECK(result.canonical.at(text(root / "d.mp4")) == text(root / "d.mp4"));
    CHECK(result.canonical.at(text(root / "e.png")) == text(root / "e.png"));
    CHECK(result.canonical.at(text(root / "empty1.mp4")) == text(root / "empty1.mp4"));
    CHECK(result.canonical.at(text(root / "empty2.mp4")) == text(root / "empty2.mp4"));
    CHECK(result.canonical.at(text(root / "gone.mp4")) == text(root / "gone.mp4"));
    CHECK(result.canonical.size() == 8);
    const DedupeResult none = dedupeByContent({});
    CHECK(none.merged == 0 && none.canonical.empty());
}

void testReportFiles() {
    const fs::path root = scratch("resoport_report");
    touch(root / "show.avc");
    touch(root / "Tunnel.mp4");
    touch(root / "logo.png");
    touch(root / "extra.mp4");
    Document doc;
    std::string error;
    CHECK(parseDocument(kFixture, doc, error));
    MediaFinder finder(text(root / "show.avc"), {});
    const std::vector<ResolvedClip> resolved = resolveClips(doc, finder);
    Report report;
    buildComposition(doc, resolved, [](const std::string&) { return 3; }, report);

    std::unordered_map<std::string, std::string> library;
    library[text(root / "Tunnel.mp4")] = "Tunnel.mp4";
    ReportContext context;
    context.sourceFile = text(root / "show.avc");
    context.sourceSha256 = "abc123";
    context.stamp = "2026-12-01 10-00-00";
    context.duplicatesMerged = 2;
    context.duplicateBytes = 8;
    context.linksSkipped = 1;
    context.backupName = backupPresetName(context.stamp);
    context.libraryNames = &library;

    const std::string json = reportJson(doc, report, context);
    const nlohmann::json parsed = nlohmann::json::parse(json);
    CHECK(parsed["format"] == "nyrexvj-resoport-report" && parsed["version"] == 1);
    CHECK(parsed["source"]["sha256"] == "abc123" && parsed["source"]["version"] == "7.22.4");
    CHECK(parsed["counts"]["clipsImported"] == 3 && parsed["counts"]["clipsMissing"] == 1 && parsed["counts"]["duplicatesMerged"] == 2);
    CHECK(parsed["cells"].size() == 9 && parsed["cellsTotal"] == 9);
    CHECK(parsed["cells"][0]["state"] == "imported" && parsed["cells"][0]["libraryFile"] == "Tunnel.mp4" && parsed["cells"][0]["deck"] == 1);
    CHECK(parsed["effects"].size() == 2 && parsed["effects"][0]["type"] == "BlurEffect" && parsed["effectsTotal"] == 1);
    CHECK(parsed["classification"].size() > 5);
    CHECK(parsed["notMigrated"]["nodes"] == doc.inventory.unreadNodes && !parsed["notMigrated"]["listed"].empty());
    CHECK(parsed["backup"] == context.backupName);
    CHECK(parsed["sourceTypes"].size() == 3);

    const std::string plain = reportText(doc, report, context);
    CHECK(plain.find("What was taken over and what was not") != std::string::npos);
    CHECK(plain.find("effects: 1 not supported") != std::string::npos);
    CHECK(plain.find("Blur (BlurEffect)") != std::string::npos);
    CHECK(plain.find("Composition/Layer/VideoTrack/RenderPass/RenderPass x2") != std::string::npos);

    Document hostile;
    CHECK(parseDocument("<Composition name='\xFF\xFE bad'><Odd v='\xC3'/></Composition>", hostile, error));
    Report hostileReport;
    buildComposition(hostile, {}, [](const std::string&) { return 1; }, hostileReport);
    const std::string hostileJson = reportJson(hostile, hostileReport, ReportContext{});
    CHECK(!nlohmann::json::parse(hostileJson).empty());

    const fs::path folder = root / "reports";
    ReportFiles written;
    CHECK(writeReportFiles(text(folder), "Club: Show/..", "2026-12-01 10-00-00", json, plain, written, error));
    CHECK(fs::exists(written.json) && fs::exists(written.text));
    CHECK(pathToUtf8Name(written.json).find("2026-12-01 10-00-00 Club_ Show_") == 0);
    std::ifstream in(written.json, std::ios::binary);
    std::string back((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(back == json);

    for (int i = 0; i < 30; ++i) {
        char stamp[32];
        std::snprintf(stamp, sizeof(stamp), "2026-11-%02d 08-00-00", i + 1);
        ReportFiles extra;
        CHECK(writeReportFiles(text(folder), "x", stamp, "{}", "t", extra, error));
    }
    touch(folder / "notes.json");
    touch(folder / "readme.txt");
    ReportFiles last;
    CHECK(writeReportFiles(text(folder), "y", "2026-12-02 08-00-00", "{}", "t", last, error));
    int jsonFiles = 0;
    int others = 0;
    for (const auto& entry : fs::directory_iterator(folder)) {
        const std::string name = pathToUtf8Name(entry.path().string());
        if (name.find("notes.json") != std::string::npos || name.find("readme.txt") != std::string::npos) {
            ++others;
        } else if (entry.path().extension() == ".json") {
            ++jsonFiles;
        }
    }
    CHECK(jsonFiles == static_cast<int>(kMaxReportFiles));
    CHECK(others == 2);
    CHECK(fs::exists(last.json) && fs::exists(last.text));
    CHECK(!fs::exists(folder / "2026-11-01 08-00-00 x.json") && !fs::exists(folder / "2026-11-01 08-00-00 x.txt"));
    CHECK(fs::exists(folder / "2026-11-30 08-00-00 x.json"));

    const fs::path blocker = root / "blocked";
    touch(blocker);
    ReportFiles refused;
    CHECK(!writeReportFiles(text(blocker / "inside"), "z", "2026-12-03 08-00-00", "{}", "t", refused, error) && !error.empty());
}

void testBackups() {
    const std::string name = backupPresetName("2026-12-01 10-00-00");
    CHECK(name == "ResoPort backup 2026-12-01 10-00-00" && isBackupPresetName(name));
    CHECK(!isBackupPresetName("My show") && !isBackupPresetName("Backup ResoPort"));
    CHECK(nvj::sanitizePresetName(name) == name);
    const std::string stamp = stampNow();
    CHECK(stamp.size() == 19 && stamp[4] == '-' && stamp[10] == ' ' && stamp[13] == '-');

    std::vector<std::string> names = {"My show", "ResoPort backup 2026-12-01 10-00-00", "ResoPort backup 2026-11-30 09-00-00", "ResoPort backup 2026-12-02 11-00-00", "ResoPort backup 2026-10-01 00-00-00", "ResoPort backup 2026-12-03 12-00-00", "ResoPort backup 2026-12-04 13-00-00", "ResoPort backup 2026-09-01 00-00-00", "Zed"};
    const std::vector<std::string> remove = backupsToRemove(names, 5);
    CHECK(remove.size() == 2);
    CHECK(remove[0] == "ResoPort backup 2026-10-01 00-00-00" && remove[1] == "ResoPort backup 2026-09-01 00-00-00");
    CHECK(backupsToRemove(names, 7).empty());
    CHECK(backupsToRemove({}, 5).empty());
    CHECK(backupsToRemove({"My show"}, 0).empty());
}

const fs::path& realFilesDir() {
    static const fs::path dir = fs::path(NYREXVJ_TEST_DATA) / "resoport";
    return dir;
}

const EffectEntry* findEffect(const Document& doc, const std::string& type, const std::string& parameter, const std::string& value) {
    for (const EffectEntry& effect : doc.inventory.effects) {
        if (effect.type != type) {
            continue;
        }
        for (const auto& item : effect.parameters) {
            if (item.first == parameter && item.second == value) {
                return &effect;
            }
        }
    }
    return nullptr;
}

bool hasClass(const std::vector<Classification>& list, const std::string& object, Fidelity fidelity, int count) {
    for (const Classification& item : list) {
        if (item.object == object && item.fidelity == fidelity && item.count == count) {
            return true;
        }
    }
    return false;
}

void testRealFiles() {
    Document old;
    std::string error;
    CHECK(loadDocument(text(realFilesDir() / "arena-7.22.4-groups-transform-text.avc"), old, error));
    CHECK(old.application == "Resolume Arena" && old.versionMajor == 7 && old.versionMinor == 22 && old.versionMicro == 4);
    CHECK(old.name == "111" && old.width == 3840 && old.height == 2160);
    CHECK(old.declaredDecks == 3 && old.declaredLayers == 3 && old.declaredColumns == 9);
    CHECK(old.decks.size() == 3 && old.decks[0].name == "Recorded");
    CHECK(old.bpm == 0.0f && old.tempoControllerEmpty);
    CHECK(old.layers.size() == 3 && old.groups.size() == 1);
    CHECK(old.layers[0].blend == "Add" && old.layers[0].opacity == 1.0f && old.layers[0].group == 0);
    CHECK(old.layers[1].blend == "Add" && old.layers[1].opacity == 0.5f && old.layers[1].group == -1);
    CHECK(old.layers[2].group == -1);
    CHECK(old.groups[0].blend == "Alpha" && old.groups[0].opacity == 1.0f);
    CHECK(old.clips.size() == 8);
    CHECK(old.clips[0].source == SourceKind::Media && old.clips[0].name == "Test Movie" && old.clips[0].path == "/Users/example/Downloads/Resize stock/HD/Test Movie.mov");
    CHECK(old.clips[3].source == SourceKind::Generator && old.clips[3].name == "Text Block");
    CHECK(old.clips[6].source == SourceKind::Router && old.clips[6].column == 3 && old.clips[6].layer == 0);
    CHECK(old.inventory.effectsTotal == 2 && old.inventory.transformsTotal == 17 && old.inventory.effects.size() == 19);
    CHECK(old.inventory.unreadNodes == 704 && old.inventory.nodes == 786);
    int inGroup = 0;
    for (const EffectEntry& effect : old.inventory.effects) {
        if (effect.group == 0) {
            ++inGroup;
            CHECK(effect.layer < 0 && effect.column < 0);
        }
    }
    CHECK(inGroup == 3);
    const EffectEntry* moved = findEffect(old, "TransformEffect", "Position X", "96.0078125");
    CHECK(moved != nullptr && moved->group < 0 && moved->layer < 0);
    const EffectEntry* scaled = findEffect(old, "TransformEffect", "Scale", "50");
    CHECK(scaled != nullptr && scaled->deck == 0 && scaled->layer == 0 && scaled->column == 0);
    CHECK(findEffect(old, "TextEffect", "Position Y", "-100") != nullptr);
    int generators = 0;
    int routers = 0;
    int media = 0;
    for (const auto& item : old.inventory.sourceTypes) {
        generators += item.first == "GeneratorVideoSource" ? item.second : 0;
        routers += item.first == "CompositionRouterVideoSource" ? item.second : 0;
        media += item.first == "VideoFormatReaderSource" ? item.second : 0;
    }
    CHECK(generators == 3 && routers == 1 && media == 4);

    std::vector<ResolvedClip> none(old.clips.size());
    Report report;
    const auto built = std::make_unique<nvj::Composition>(buildComposition(old, none, [](const std::string&) { return -1; }, report));
    CHECK(built->resolution == nvj::resolutionIndexFor(3840, 2160) && report.resolutionMatched);
    CHECK(!report.tempoTaken && built->bpm == nvj::Composition{}.bpm);
    CHECK(built->layers[0].group == 1 && built->layers[1].group == 0 && built->layers[2].group == 0);
    CHECK(built->layers[0].blend == nvj::BlendAdd && built->layers[1].opacity == 0.5f);
    CHECK(built->groups[0].blend == nvj::BlendNormal && built->groups[0].opacity == 1.0f);
    CHECK(report.groupsTaken == 1 && report.groupsSkipped == 0 && report.layersGrouped == 1 && report.layersGroupLost == 0);
    CHECK(report.clipsMissing == 4 && report.clipsGenerator == 1 && report.textClipsHeldBack == 2 && report.clipsRouter == 1 && report.cellsTotal == 8);
    const std::vector<Classification> classes = classify(old, report);
    CHECK(hasClass(classes, "layer groups (membership, blend mode, opacity)", Fidelity::Exact, 1));
    bool tempoReason = false;
    for (const Classification& item : classes) {
        tempoReason = tempoReason || (item.object == "tempo" && item.fidelity == Fidelity::NotSupported && item.reason.find("tempo controller is empty") != std::string::npos);
    }
    CHECK(tempoReason);
    const std::string reportText = nvj::resoport::reportText(old, report, ReportContext{});
    CHECK(reportText.find("layer group 1: TextBlock") != std::string::npos);
    CHECK(reportText.find("Position X=96.0078125") != std::string::npos);
    const nlohmann::json json = nlohmann::json::parse(nvj::resoport::reportJson(old, report, ReportContext{}));
    CHECK(json["counts"]["groupsTaken"] == 1 && json["counts"]["layersGrouped"] == 1);
    bool groupEffects = false;
    for (const auto& effect : json["effects"]) {
        groupEffects = groupEffects || effect["group"] == 1;
    }
    CHECK(groupEffects);

    Document made;
    CHECK(loadDocument(text(realFilesDir() / "arena-7.29.0-four-groups-ffgl.avc"), made, error));
    CHECK(made.versionMajor == 7 && made.versionMinor == 29 && made.versionMicro == 0);
    CHECK(made.declaredDecks == 1 && made.declaredLayers == 8 && made.declaredColumns == 6);
    CHECK(made.decks.size() == 1 && made.decks[0].name == "Kosmik Selftest");
    CHECK(made.layers.size() == 8 && made.groups.size() == 4);
    for (int i = 0; i < 8; ++i) {
        CHECK(made.layers[static_cast<size_t>(i)].group == i / 2);
    }
    CHECK(made.clips.size() == 13);
    for (const ClipInfo& clip : made.clips) {
        CHECK(clip.source == SourceKind::Generator);
    }
    CHECK(made.inventory.effectsTotal == 2 && made.inventory.transformsTotal == 14);
    CHECK(findEffect(made, "FFGLEffect", "Amount", "0.5") != nullptr);
    CHECK(made.tempoControllerEmpty && made.bpm == 0.0f);
    Report madeReport;
    const auto madeBuilt = std::make_unique<nvj::Composition>(buildComposition(made, std::vector<ResolvedClip>(made.clips.size()), [](const std::string&) { return -1; }, madeReport));
    CHECK(madeBuilt->layers[0].group == 1 && madeBuilt->layers[1].group == 1 && madeBuilt->layers[2].group == 2 && madeBuilt->layers[3].group == 2);
    CHECK(madeBuilt->layers[4].group == 3 && madeBuilt->layers[5].group == 3 && madeBuilt->layers[6].group == 4 && madeBuilt->layers[7].group == 4);
    CHECK(madeBuilt->layerCount == 8);
    CHECK(madeReport.groupsTaken == 4 && madeReport.groupsSkipped == 0 && madeReport.layersGrouped == 8 && madeReport.layersGroupLost == 0);
    CHECK(madeReport.layersSkipped == 0);
    const std::vector<Classification> madeClasses = classify(made, madeReport);
    CHECK(hasClass(madeClasses, "layer groups (membership, blend mode, opacity)", Fidelity::Exact, 4));
    CHECK(!hasClass(madeClasses, "layer groups", Fidelity::NotSupported, 2));
}

void testGroupEdges() {
    Document doc;
    std::string error;
    CHECK(parseDocument("<Composition numLayers='3'><Group><VideoTrack><ChoosableMixer name='Blend'><RenderPass type='Multiply'><Params><ParamRange name='Opacity' value='0.25'/></Params></RenderPass></ChoosableMixer></VideoTrack></Group><Group/><Group/><Layer layerIndex='0' layerGroup='0'/><Layer layerIndex='1' layerGroup='2'/><Layer layerIndex='2' layerGroup='9'/></Composition>", doc, error));
    CHECK(doc.groups.size() == 3 && doc.groups[0].blend == "Multiply" && doc.groups[0].opacity == 0.25f);
    CHECK(doc.layers.size() == 3 && doc.layers[0].group == 0 && doc.layers[1].group == 2 && doc.layers[2].group == 9);
    Report report;
    const auto built = std::make_unique<nvj::Composition>(buildComposition(doc, std::vector<ResolvedClip>(), [](const std::string&) { return -1; }, report));
    CHECK(built->layers[0].group == 1 && built->layers[1].group == 3 && built->layers[2].group == 0);
    CHECK(built->groups[0].blend == nvj::BlendMultiply && built->groups[0].opacity == 0.25f);
    CHECK(built->groups[1].blend == nvj::BlendNormal);
    CHECK(report.groupsTaken == 2 && report.groupsSkipped == 1 && report.layersGrouped == 2 && report.layersGroupLost == 1);
    CHECK(hasClass(classify(doc, report), "layers in a group", Fidelity::NotSupported, 1));

    CHECK(parseDocument("<Composition><Layer layerIndex='0' layerGroup='x'/><Layer layerIndex='1' layerGroup='-5'/></Composition>", doc, error));
    CHECK(doc.layers[0].group == -1 && doc.layers[1].group == -5);
    Report none;
    const auto plain = std::make_unique<nvj::Composition>(buildComposition(doc, std::vector<ResolvedClip>(), [](const std::string&) { return -1; }, none));
    CHECK(plain->layers[0].group == 0 && plain->layers[1].group == 0 && none.groupsTaken == 0 && none.layersGroupLost == 0);
}

void testImportIsOneUndoStepAndSurvivesSaving() {
    const fs::path root = scratch("resoport_undo");
    touch(root / "show.avc");
    touch(root / "Tunnel.mp4");
    touch(root / "logo.png");
    touch(root / "extra.mp4");
    Document doc;
    std::string error;
    CHECK(parseDocument(kFixture, doc, error));
    MediaFinder finder(text(root / "show.avc"), {});
    const std::vector<ResolvedClip> resolved = resolveClips(doc, finder);
    Report report;
    const auto imported = std::make_unique<nvj::Composition>(buildComposition(doc, resolved, [&](const std::string& file) {
        return file == text(root / "Tunnel.mp4") ? 5 : (file == text(root / "logo.png") ? 6 : 7);
    }, report));

    const auto open = std::make_unique<nvj::Composition>();
    open->name = "Open show";
    open->bpm = 99.0f;
    open->layers[0].opacity = 0.6f;
    open->layers[2].setCell(1, 4);
    const auto before = std::make_unique<nvj::Composition>(*open);

    nvj::EditHistory history;
    history.reset(*open);
    *open = *imported;
    history.observe(*open, 0.5, false);
    history.observe(*open, 0.5, false);
    CHECK(history.undoCount() == 1);
    CHECK(open->layers[0].cells[0] == 5 && open->layers[1].cells[2] == 6);
    CHECK(history.undo(*open, 100000));
    CHECK(open->layers[0].cells == before->layers[0].cells);
    CHECK(open->layers[0].opacity == 0.6f);
    CHECK(open->layers[2].cells[1] == 4);
    CHECK(open->layers[0].blend == before->layers[0].blend);
    CHECK(history.redo(*open, 100000));
    CHECK(open->layers[0].cells[0] == 5);
    CHECK(open->layers[0].blend == nvj::BlendAdd && open->layers[0].opacity == 0.5f);

    const std::string json = nvj::compositionToJson(*imported);
    const auto loaded = std::make_unique<nvj::Composition>();
    CHECK(nvj::compositionFromJson(json, *loaded, error));
    CHECK(loaded->name == imported->name && loaded->bpm == imported->bpm && loaded->resolution == imported->resolution);
    CHECK(loaded->deckUsed == imported->deckUsed && loaded->deckNames == imported->deckNames);
    CHECK(loaded->activeDeck == imported->activeDeck);
    for (int d = 0; d < nvj::kDeckCount; ++d) {
        for (int l = 0; l < nvj::kLayerCount; ++l) {
            const bool active = d == imported->activeDeck;
            const nvj::Layer& a = active ? loaded->layers[static_cast<size_t>(l)] : loaded->decks[static_cast<size_t>(d)].layers[static_cast<size_t>(l)];
            const nvj::Layer& b = active ? imported->layers[static_cast<size_t>(l)] : imported->decks[static_cast<size_t>(d)].layers[static_cast<size_t>(l)];
            CHECK(a.cells == b.cells && a.blend == b.blend && a.opacity == b.opacity);
        }
    }
    CHECK(loaded->decks[2].layers[3].cells[7] == 7);
    CHECK(loaded->layers[0].cells[0] == 5 && loaded->layers[1].cells[2] == 6 && loaded->layers[0].blend == nvj::BlendAdd);
}


ClipInfo mediaClip(int deck, int layer, int column, const std::string& name, const std::string& path) {
    ClipInfo clip;
    clip.id = "d" + std::to_string(deck + 1) + "-l" + std::to_string(layer + 1) + "-c" + std::to_string(column + 1);
    clip.deck = deck;
    clip.layer = layer;
    clip.column = column;
    clip.name = name;
    clip.path = path;
    clip.source = SourceKind::Media;
    return clip;
}

void writeBytes(const fs::path& file, const std::string& bytes) {
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    std::ofstream out(file, std::ios::binary);
    out << bytes;
}

void testSameNameFiles() {
    const fs::path root = scratch("resoport_same_name");
    touch(root / "show.avc");
    writeBytes(root / "a" / "Loop.mp4", "first loop");
    writeBytes(root / "b" / "Loop.mp4", "second loop, longer");
    writeBytes(root / "c" / "Twin.mp4", "same bytes");
    writeBytes(root / "d" / "Twin.mp4", "same bytes");
    writeBytes(root / "only" / "Solo.mp4", "solo");

    MediaFinder finder(text(root / "show.avc"), {});
    const MediaMatch plain = finder.lookup("/elsewhere/Loop.mp4");
    CHECK(plain.state == MatchState::Ambiguous && plain.file.empty() && plain.candidates.size() == 2);
    CHECK(finder.find("/elsewhere/Loop.mp4").empty());

    const MediaMatch hinted = finder.lookup("/old/disk/b/Loop.mp4");
    CHECK(hinted.state == MatchState::Found && hinted.file == text(root / "b" / "Loop.mp4"));

    const MediaMatch twins = finder.lookup("/old/Twin.mp4");
    CHECK(twins.state == MatchState::Found && twins.how == "identical copies");

    const MediaMatch solo = finder.lookup("C:\\Users\\vj\\Videos\\Solo.mp4");
    CHECK(solo.state == MatchState::Found && solo.file == text(root / "only" / "Solo.mp4"));

    Document doc;
    doc.declaredDecks = 1;
    doc.decks.push_back(DeckInfo{"One"});
    doc.clips.push_back(mediaClip(0, 0, 0, "Loop A", "/elsewhere/Loop.mp4"));
    doc.clips.push_back(mediaClip(0, 0, 1, "Loop B", "/elsewhere/Loop.mp4"));
    std::vector<ResolvedClip> resolved = resolveClips(doc, finder);
    CHECK(resolved.size() == 2 && resolved[0].ambiguous && resolved[1].ambiguous && resolved[0].candidates.size() == 2);

    Report report;
    const auto before = std::make_unique<nvj::Composition>(buildComposition(doc, resolved, [](const std::string&) { return 3; }, report));
    CHECK(report.clipsAmbiguous == 2 && report.clipsImported == 0 && report.ambiguous.size() == 1);
    CHECK(before->layers[0].cells[0] == -1);
    CHECK(report.cells.size() == 2 && report.cells[0].state == CellState::Ambiguous && report.cells[0].candidates.size() == 2);

    CHECK(chooseCandidate(resolved, doc, "/elsewhere/Loop.mp4", text(root / "a" / "Loop.mp4")));
    CHECK(!chooseCandidate(resolved, doc, "/elsewhere/Loop.mp4", text(root / "a" / "Other.mp4")));
    CHECK(!resolved[0].ambiguous && !resolved[1].ambiguous && resolved[0].file == text(root / "a" / "Loop.mp4"));
    Report chosen;
    const auto after = std::make_unique<nvj::Composition>(buildComposition(doc, resolved, [](const std::string&) { return 3; }, chosen));
    CHECK(chosen.clipsImported == 2 && chosen.clipsAmbiguous == 0 && after->layers[0].cells[0] == 3 && after->layers[0].cells[1] == 3);
}

void testPathForms() {
    const RecordedPath windows = parseRecordedPath("C:\\Media\\Sub Folder\\Clip.mp4");
    CHECK(windows.absolute && windows.windowsStyle && !windows.uri);
    CHECK(windows.components.size() == 3 && windows.name == "Clip.mp4");

    const RecordedPath uri = parseRecordedPath("file:///C:/Media/Clip%20One%20%C3%A4.mp4");
    CHECK(uri.uri && uri.windowsStyle && uri.absolute && uri.name == "Clip One \xC3\xA4.mp4");

    const RecordedPath posix = parseRecordedPath("file:///Users/vj/Movies/Loop.mov");
    CHECK(posix.uri && posix.absolute && !posix.windowsStyle && posix.native == "/Users/vj/Movies/Loop.mov");

    const RecordedPath unc = parseRecordedPath("\\\\server\\share\\a.mp4");
    CHECK(unc.absolute && unc.windowsStyle && unc.name == "a.mp4");

    const RecordedPath relative = parseRecordedPath("..\\media\\a.mp4");
    CHECK(!relative.absolute && relative.parentSteps && relative.name == "a.mp4");

    const RecordedPath quoted = parseRecordedPath("  \"Loops/a.mp4\"  ");
    CHECK(!quoted.absolute && quoted.components.size() == 2 && quoted.name == "a.mp4");

    CHECK(parseRecordedPath("").name.empty());
    CHECK(parseRecordedPath("/").name.empty());
    CHECK(parseRecordedPath(std::string(10000, 'a')).original.size() == kMaxRecordedPath);

    CHECK(foldName("Cafe\xCC\x81.mp4") == foldName("Caf\xC3\xA9.mp4"));
    CHECK(foldName("LOGO.PNG") == foldName("logo.png"));
    CHECK(foldName("A.mp4") != foldName("B.mp4"));

    const fs::path root = scratch("resoport_unicode");
    touch(root / "show.avc");
    touch(root / nvj::pathFromUtf8("Caf\xC3\xA9 Loop.mp4"));
    MediaFinder finder(text(root / "show.avc"), {});
    const MediaMatch decomposed = finder.lookup("/old/Cafe\xCC\x81 Loop.mp4");
    CHECK(decomposed.state == MatchState::Found);
    const MediaMatch encoded = finder.lookup("file:///old/Caf%C3%A9%20Loop.mp4");
    CHECK(encoded.state == MatchState::Found);
}

void testExternalFiles() {
    const fs::path root = scratch("resoport_external_root");
    const fs::path outside = scratch("resoport_external_other");
    touch(root / "show.avc");
    touch(root / "inside.mp4");
    touch(outside / "far.mp4");

    Document doc;
    doc.declaredDecks = 1;
    doc.decks.push_back(DeckInfo{"One"});
    doc.clips.push_back(mediaClip(0, 0, 0, "Near", "/old/inside.mp4"));
    doc.clips.push_back(mediaClip(0, 0, 1, "Far", text(outside / "far.mp4")));

    MediaFinder finder(text(root / "show.avc"), {});
    const std::vector<ResolvedClip> resolved = resolveClips(doc, finder);
    CHECK(!resolved[0].external && resolved[1].external && resolved[1].file == text(outside / "far.mp4"));
    const std::vector<std::string> folders = externalFolders(doc, resolved);
    CHECK(folders.size() == 1 && folders[0] == text(outside));

    Report blocked;
    BuildOptions refuse;
    refuse.allowExternal = false;
    const auto closed = std::make_unique<nvj::Composition>(buildComposition(doc, resolved, [](const std::string&) { return 4; }, blocked, refuse));
    CHECK(blocked.clipsExternal == 1 && blocked.clipsImported == 1 && blocked.external.size() == 1);
    CHECK(closed->layers[0].cells[0] == 4 && closed->layers[0].cells[1] == -1);
    CHECK(blocked.neededFiles.size() == 1 && blocked.neededFiles[0] == text(root / "inside.mp4"));

    Report allowed;
    const auto open = std::make_unique<nvj::Composition>(buildComposition(doc, resolved, [](const std::string&) { return 4; }, allowed));
    CHECK(allowed.clipsExternal == 0 && allowed.clipsImported == 2 && allowed.neededFiles.size() == 2);
    CHECK(open->layers[0].cells[1] == 4);

    MediaFinder wide(text(root / "show.avc"), {text(outside)});
    const std::vector<ResolvedClip> widened = resolveClips(doc, wide);
    CHECK(!widened[1].external);
}

void testPlaceholdersLabelsAndCollisions() {
    const fs::path root = scratch("resoport_placeholders");
    touch(root / "show.avc");
    touch(root / "here.mp4");

    Document doc;
    doc.declaredDecks = 3;
    doc.decks.push_back(DeckInfo{"First"});
    doc.decks.push_back(DeckInfo{"Empty on purpose"});
    doc.decks.push_back(DeckInfo{"Third"});
    doc.clips.push_back(mediaClip(0, 0, 0, "Intro \xC3\xA4\xE4\xB8\xAD", "/old/here.mp4"));
    doc.clips.push_back(mediaClip(0, 0, 1, "Gone", "/old/gone.mp4"));
    doc.clips.push_back(mediaClip(0, 1, 0, "Winner", "/old/here.mp4"));
    doc.clips.push_back(mediaClip(0, 1, 0, "Loser", "/old/here.mp4"));
    doc.clips.push_back(mediaClip(2, 0, 0, "Third deck", "/old/here.mp4"));
    doc.clips.push_back(mediaClip(0, 0, 32, "Beyond", "/old/here.mp4"));

    MediaFinder finder(text(root / "show.avc"), {});
    const std::vector<ResolvedClip> resolved = resolveClips(doc, finder);

    std::vector<std::string> asked;
    BuildOptions options;
    options.placeholderFor = [&](const std::string& fileName) {
        asked.push_back(fileName);
        return 9;
    };
    options.clipNameAt = [](int index) { return "lib" + std::to_string(index); };
    Report report;
    const auto comp = std::make_unique<nvj::Composition>(buildComposition(doc, resolved, [](const std::string&) { return 2; }, report, options));

    CHECK(comp->deckUsed[0] && comp->deckUsed[1] && comp->deckUsed[2] && !comp->deckUsed[3]);
    CHECK(comp->deckNames[1] == "Empty on purpose");
    CHECK(report.decksImported == 3 && report.decksEmpty == 1);
    CHECK(report.clipsImported == 3 && report.clipsMissing == 1 && report.placeholders == 1 && report.placeholdersLost == 0);
    CHECK(asked.size() == 1 && asked[0] == "gone.mp4");
    CHECK(comp->layers[0].cells[0] == 2 && comp->layers[0].cells[1] == 9);
    CHECK(comp->layers[0].labelFor(0, "lib2") == "Intro \xC3\xA4\xE4\xB8\xAD");
    CHECK(comp->layers[0].labelFor(0, "other").empty());
    CHECK(comp->layers[0].labelFor(1, "lib9") == "Gone");
    CHECK(comp->layers[1].cells[0] == 2 && comp->layers[1].labelFor(0, "lib2") == "Winner");
    CHECK(report.cellsCollided == 1);
    CHECK(report.clipsSkippedPosition == 1 && report.columnsSkipped == 0);
    CHECK(report.labelsKept == 4);
    CHECK(comp->decks[2].layers[0].cells[0] == 2 && comp->decks[2].layers[0].labelFor(0, "lib2") == "Third deck");

    bool sawCollision = false;
    for (const CellResult& cell : report.cells) {
        sawCollision = sawCollision || (cell.state == CellState::Collided && cell.name == "Loser");
    }
    CHECK(sawCollision);

    nvj::Layer layer;
    layer.setCell(0, 2);
    layer.labels.set(0, "Name", "lib2");
    layer.setCell(0, 3);
    CHECK(layer.labels[0].text.empty() && layer.labelFor(0, "lib3").empty());

    BuildOptions lost;
    lost.placeholderFor = [](const std::string&) { return -1; };
    Report lostReport;
    const auto lostComp = std::make_unique<nvj::Composition>(buildComposition(doc, resolved, [](const std::string&) { return 2; }, lostReport, lost));
    CHECK(lostReport.placeholdersLost == 1 && lostReport.placeholders == 0 && lostComp->layers[0].cells[1] == -1);

    BuildOptions chosen;
    chosen.deckSelected = {true, false, false};
    Report picked;
    const auto pickedComp = std::make_unique<nvj::Composition>(buildComposition(doc, resolved, [](const std::string&) { return 2; }, picked, chosen));
    CHECK(pickedComp->deckUsed[0] && !pickedComp->deckUsed[1] && !pickedComp->deckUsed[2]);
    CHECK(picked.decksDeselected == 2 && picked.clipsDeselected == 1 && picked.decksImported == 1);
}

void testLongNamesAndLimits() {
    Document doc;
    doc.declaredDecks = 2;
    doc.decks.push_back(DeckInfo{std::string(200, 'x')});
    doc.decks.push_back(DeckInfo{std::string(39, 'z') + "\xC3\xA4\xC3\xA4"});
    for (int i = 0; i < 40; ++i) {
        doc.clips.push_back(mediaClip(i / 32, (i / 8) % 4, i % 8, "Clip " + std::to_string(i), "/old/missing" + std::to_string(i) + ".mp4"));
    }
    doc.clips.push_back(mediaClip(1, 3, 7, std::string(300, 'y') + "\xC3\xA4", "/old/long.mp4"));
    doc.name = std::string(63, 'a') + "\xC3\xA4\xC3\xA4";
    const fs::path root = scratch("resoport_limits");
    touch(root / "show.avc");
    touch(root / "long.mp4");
    MediaFinder finder(text(root / "show.avc"), {});
    const std::vector<ResolvedClip> resolved = resolveClips(doc, finder);
    BuildOptions options;
    options.clipNameAt = [](int) { return std::string("lib"); };
    Report report;
    const auto comp = std::make_unique<nvj::Composition>(buildComposition(doc, resolved, [](const std::string&) { return 1; }, report, options));
    CHECK(report.missing.size() == 40);
    CHECK(report.missing.size() > kMaxListed);
    CHECK(comp->name.size() <= 64);
    bool valid = true;
    for (size_t i = 0; i < comp->name.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(comp->name[i]);
        if (c >= 0xC0u && (i + 1 >= comp->name.size() || (static_cast<unsigned char>(comp->name[i + 1]) & 0xC0u) != 0x80u)) {
            valid = false;
        }
    }
    CHECK(valid);
    CHECK(comp->decks[1].layers[3].labelFor(7, "lib").size() == nvj::kMaxCellLabel);
    CHECK(comp->deckNames[0] == std::string(40, 'x'));
    CHECK(comp->deckNames[1] == std::string(39, 'z'));
}

void testMergeDecks() {
    nvj::Composition target;
    target.deckUsed[0] = true;
    target.activeDeck = 0;
    target.layers[0].setCell(0, 1);
    target.deckUsed[1] = true;
    target.deckNames[1] = "Keep me";

    nvj::Composition imported;
    imported.deckUsed[0] = true;
    imported.deckUsed[2] = true;
    imported.deckNames[0] = "In A";
    imported.deckNames[2] = "In C";
    imported.decks[2].layers[1].setCell(3, 6);
    CHECK(usedDecks(imported) == std::vector<int>({0, 2}));

    const MergeResult merged = mergeDecks(target, imported, usedDecks(imported));
    CHECK(merged.decksPlaced == 2 && merged.decksNoRoom == 0 && merged.slots == std::vector<int>({2, 3}));
    CHECK(target.deckNames[1] == "Keep me" && target.deckNames[2] == "In A" && target.deckNames[3] == "In C");
    CHECK(target.decks[3].layers[1].cells[3] == 6);
    CHECK(target.layers[0].cells[0] == 1 && target.activeDeck == 0);

    nvj::Composition full;
    for (int d = 0; d < nvj::kDeckCount; ++d) {
        full.deckUsed[static_cast<size_t>(d)] = true;
    }
    const MergeResult none = mergeDecks(full, imported, usedDecks(imported));
    CHECK(none.decksPlaced == 0 && none.decksNoRoom == 2 && none.slots.empty());
}

void testClipNamesSurviveSaving() {
    nvj::Composition comp;
    comp.layers[0].setCell(0, 3);
    const std::string library = nvj::clipLibrary()[3].name;
    comp.layers[0].labels.set(0, "Opener \xC3\xA4", library);
    comp.layers[0].setCell(1, 4);
    const std::string json = nvj::compositionToJson(comp);
    nvj::Composition loaded;
    std::string error;
    CHECK(nvj::compositionFromJson(json, loaded, error));
    CHECK(loaded.layers[0].labelFor(0, library) == "Opener \xC3\xA4");
    CHECK(loaded.layers[0].labelFor(1, nvj::clipLibrary()[4].name).empty());

    nvj::Composition plain;
    plain.layers[0].setCell(0, 3);
    CHECK(nvj::compositionToJson(plain).find("\"labels\"") == std::string::npos);

    nvj::Composition swapped;
    swapped.layers[0].setCell(0, 3);
    swapped.layers[0].labels.set(0, "Stale", "something else");
    CHECK(nvj::compositionToJson(swapped).find("Stale") == std::string::npos);
}

void testTransformIsReported() {
    const std::string xml = R"xml(<?xml version='1.0' encoding='utf-8'?>
<Composition name="T" numDecks="1" numLayers="1" numColumns="1">
	<Deck name="D" uniqueId="1">
		<Layer uniqueId="2">
			<Clip name="c" layerIndex="0" columnIndex="0">
				<VideoTrack><PositionParams><Params name="Position"><Param name="X" value="5"/></Params></PositionParams></VideoTrack>
			</Clip>
		</Layer>
	</Deck>
</Composition>)xml";
    Document doc;
    std::string error;
    CHECK(parseDocument(xml, doc, error));
    CHECK(doc.adapter.id == "resolume-unknown" || doc.adapter.id == "unknown");
    Report report;
    buildComposition(doc, {}, [](const std::string&) { return 1; }, report);
    const std::vector<Classification> classes = classify(doc, report);
    bool adapterNoted = false;
    for (const Classification& item : classes) {
        adapterNoted = adapterNoted || item.object == "file version";
    }
    CHECK(adapterNoted);
}

void testAdapters() {
    CHECK(adapterFor("Resolume Arena", 7, 22, 4).verified);
    CHECK(adapterFor("Resolume Arena", 7, 29, 0).verified);
    CHECK(!adapterFor("Resolume Arena", 7, 25, 1).verified);
    CHECK(adapterFor("Resolume Arena", 7, 25, 1).id == "resolume-7");
    CHECK(adapterFor("Resolume Avenue", 8, 0, 0).id == "resolume-unknown" && !adapterFor("Resolume Avenue", 8, 0, 0).verified);
    CHECK(adapterFor("Something else", 1, 0, 0).id == "unknown");
}


void setDataDir(const std::string& path) {
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", path.c_str());
#else
    setenv("NYREXVJ_DATA_DIR", path.c_str(), 1);
#endif
}

bool sameBytes(const fs::path& file, const std::string& expected) {
    std::ifstream in(file, std::ios::binary);
    const std::string got((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return got == expected;
}

void testChunkedCopy() {
    const fs::path data = scratch("resoport_data_chunk");
    setDataDir(text(data));
    const fs::path source = scratch("resoport_chunk_source");
    std::string big(3 * 1024 * 1024 + 123, 'q');
    big[1000] = 'z';
    writeBytes(source / "Big.mp4", big);

    unsigned long long seen = 0;
    nvj::ImportControl control;
    control.progress = [&seen](unsigned long long bytes) { seen += bytes; };
    const nvj::ImportResult done = nvj::importAsset(text(source / "Big.mp4"), &control);
    CHECK(done.kind == nvj::ImportKind::Media && done.added && done.bytes == big.size() && seen == big.size());
    CHECK(sameBytes(fs::path(done.target), big));

    std::atomic<bool> stop{true};
    nvj::ImportControl stopped;
    stopped.cancel = &stop;
    writeBytes(source / "Other.mp4", "other");
    const nvj::ImportResult cancelled = nvj::importAsset(text(source / "Other.mp4"), &stopped);
    std::error_code ec;
    CHECK(cancelled.kind == nvj::ImportKind::Cancelled && !fs::exists(fs::path(nvj::mediaDirectory()) / "Other.mp4", ec));

    const nvj::ImportResult again = nvj::importAsset(text(source / "Big.mp4"), &control);
    CHECK(again.kind == nvj::ImportKind::Media && !again.added && again.target == done.target);
}

void testStagingTransaction() {
    const fs::path data = scratch("resoport_data_stage");
    setDataDir(text(data));
    const fs::path source = scratch("resoport_stage_source");
    writeBytes(source / "One.mp4", "content one");
    writeBytes(source / "Two.mp4", "content two");
    writeBytes(source / "Copy of Two.mp4", "content two");
    writeBytes(source / "Three.png", "content three");
    const auto file = [&](const char* name) { return text(source / name); };
    const fs::path media = fs::path(nvj::mediaDirectory());
    std::error_code ec;

    nvj::resoport::Progress progress;
    nvj::resoport::StageRequest request;
    request.files = {file("One.mp4"), file("Two.mp4"), file("Copy of Two.mp4"), file("Three.png")};
    request.backupOf = std::make_shared<nvj::Composition>();
    const nvj::resoport::StageResult ok = nvj::resoport::stageMedia(request, progress);
    CHECK(ok.ok && !ok.cancelled && ok.failures.empty());
    CHECK(ok.copied == 3 && ok.duplicatesMerged == 1 && ok.created.size() == 3 && ok.libraryNames.size() == 4);
    CHECK(ok.libraryNames.at(file("Copy of Two.mp4")) == ok.libraryNames.at(file("Two.mp4")) || ok.libraryNames.at(file("Copy of Two.mp4")) == "Copy of Two.mp4");
    CHECK(!ok.backupName.empty() && isBackupPresetName(ok.backupName));
    CHECK(progress.filesDone.load() == progress.filesTotal.load() && progress.bytesDone.load() == progress.bytesTotal.load());
    CHECK(fs::exists(media / "One.mp4", ec) && fs::exists(media / "Three.png", ec));

    nvj::resoport::Progress second;
    const nvj::resoport::StageResult again = nvj::resoport::stageMedia(request, second);
    CHECK(again.ok && again.copied == 0 && again.existing == 3 && again.created.empty());
    int failed = 0;
    CHECK(nvj::resoport::rollbackCreated(again.created, failed) == 0 && failed == 0);
    CHECK(fs::exists(media / "One.mp4", ec));

    writeBytes(source / "Four.mp4", "content four");
    writeBytes(source / "Five.mp4", "content five");
    const std::string before = [&]() {
        std::string names;
        for (const auto& entry : fs::directory_iterator(media, ec)) {
            names += pathToUtf8Name(entry.path().string()) + ";";
        }
        return names;
    }();

    writeBytes(source / "Zulu.mp4", "content zulu");
    nvj::resoport::StageRequest failing;
    failing.files = {file("Four.mp4"), file("Zulu.mp4"), file("One.mp4")};
    failing.importer = [](const std::string& path, const nvj::ImportControl* control) {
        if (path.find("Zulu") != std::string::npos) {
            nvj::ImportResult result;
            result.kind = nvj::ImportKind::Failed;
            result.name = "Zulu.mp4";
            result.reason = "disk error";
            return result;
        }
        return nvj::importAsset(path, control);
    };
    nvj::resoport::Progress failingProgress;
    const nvj::resoport::StageResult broken = nvj::resoport::stageMedia(failing, failingProgress);
    CHECK(!broken.ok && !broken.cancelled && broken.rolledBack == 1 && broken.rollbackFailed == 0);
    CHECK(broken.failures.size() == 1 && broken.failures[0].kind == nvj::resoport::FailureKind::Copy && broken.failures[0].subject == "Zulu.mp4");
    CHECK(!fs::exists(media / "Four.mp4", ec) && fs::exists(media / "One.mp4", ec));
    std::string after;
    for (const auto& entry : fs::directory_iterator(media, ec)) {
        after += pathToUtf8Name(entry.path().string()) + ";";
    }
    CHECK(after == before);

    nvj::resoport::StageRequest stopping;
    stopping.files = {file("Four.mp4"), file("Five.mp4")};
    nvj::resoport::Progress stopProgress;
    int seenFiles = 0;
    stopping.importer = [&](const std::string& path, const nvj::ImportControl* control) {
        const nvj::ImportResult result = nvj::importAsset(path, control);
        if (++seenFiles == 1) {
            stopProgress.cancel.store(true);
        }
        return result;
    };
    const nvj::resoport::StageResult stopped = nvj::resoport::stageMedia(stopping, stopProgress);
    CHECK(!stopped.ok && stopped.cancelled && stopped.rolledBack == 1);
    CHECK(!fs::exists(media / "Four.mp4", ec) && !fs::exists(media / "Five.mp4", ec) && fs::exists(media / "One.mp4", ec));

    nvj::resoport::Progress early;
    early.cancel.store(true);
    const nvj::resoport::StageResult before0 = nvj::resoport::stageMedia(stopping, early);
    CHECK(!before0.ok && before0.cancelled && before0.created.empty() && !fs::exists(media / "Four.mp4", ec));

    nvj::resoport::StageRequest roomless;
    roomless.files = {file("Four.mp4")};
    nvj::resoport::Progress roomProgress;
    const nvj::resoport::StageResult noRoom = nvj::resoport::stageMedia(roomless, roomProgress, [](const std::string&, unsigned long long& available) {
        available = 1024;
        return true;
    });
    CHECK(!noRoom.ok && noRoom.failures.size() == 1 && noRoom.failures[0].kind == nvj::resoport::FailureKind::Space && !fs::exists(media / "Four.mp4", ec));

    nvj::resoport::StageRequest skipping;
    skipping.files = {file("Four.mp4"), file("Five.mp4")};
    skipping.importer = [](const std::string& path, const nvj::ImportControl* control) {
        if (path.find("Five") != std::string::npos) {
            nvj::ImportResult result;
            result.kind = nvj::ImportKind::TooLarge;
            result.name = "Five.mp4";
            result.reason = "file is larger than 256 MiB";
            return result;
        }
        return nvj::importAsset(path, control);
    };
    nvj::resoport::Progress skipProgress;
    const nvj::resoport::StageResult skipped = nvj::resoport::stageMedia(skipping, skipProgress);
    CHECK(skipped.ok && skipped.skipped == 1 && skipped.copied == 1 && skipped.failures.size() == 1 && skipped.failures[0].kind == nvj::resoport::FailureKind::Skipped);
    CHECK(skipped.libraryNames.size() == 1);
    CHECK(!nvj::resoport::summarizeFailures(skipped.failures, 5).empty());

    writeBytes(source / "Six.mp4", "content six");
    writeBytes(source / "Zzz.mp4", "content zzz");
    nvj::resoport::StageRequest throwing;
    throwing.files = {file("Six.mp4"), file("Zzz.mp4")};
    throwing.importer = [](const std::string& path, const nvj::ImportControl* control) -> nvj::ImportResult {
        if (path.find("Zzz") != std::string::npos) {
            throw std::runtime_error("importer broke");
        }
        return nvj::importAsset(path, control);
    };
    nvj::resoport::Progress throwProgress;
    const nvj::resoport::StageResult thrown = nvj::resoport::stageMedia(throwing, throwProgress);
    CHECK(!thrown.ok && !thrown.cancelled && thrown.rolledBack == 1 && thrown.rollbackFailed == 0);
    CHECK(thrown.failures.size() == 1 && thrown.failures[0].kind == nvj::resoport::FailureKind::Internal && thrown.failures[0].reason.find("importer broke") != std::string::npos);
    CHECK(!fs::exists(media / "Six.mp4", ec) && !fs::exists(media / "Zzz.mp4", ec) && fs::exists(media / "Four.mp4", ec));

    nvj::resoport::StageRequest oddThrow;
    oddThrow.files = {file("Six.mp4"), file("Zzz.mp4")};
    oddThrow.importer = [](const std::string& path, const nvj::ImportControl* control) -> nvj::ImportResult {
        if (path.find("Zzz") != std::string::npos) {
            throw 7;
        }
        return nvj::importAsset(path, control);
    };
    nvj::resoport::Progress oddProgress;
    const nvj::resoport::StageResult odd = nvj::resoport::stageMedia(oddThrow, oddProgress);
    CHECK(!odd.ok && odd.rolledBack == 1 && odd.failures.size() == 1 && odd.failures[0].kind == nvj::resoport::FailureKind::Internal);
    CHECK(!fs::exists(media / "Six.mp4", ec));
}

}

void testTextGeneratorsBecomeTextClips() {
    Document old;
    std::string error;
    CHECK(loadDocument(text(realFilesDir() / "arena-7.22.4-groups-transform-text.avc"), old, error));
    std::vector<const ClipInfo*> texts;
    for (const ClipInfo& clip : old.clips) {
        if (clip.source == SourceKind::Generator && isTextGenerator(clip.generatorType)) {
            texts.push_back(&clip);
        }
    }
    CHECK(texts.size() == 2);
    if (texts.size() == 2) {
        CHECK(texts[0]->generatorType == "BlockTextGenerator" && texts[0]->name == "Text Block" && texts[0]->textFound && texts[0]->text == "Resolume");
        CHECK(texts[1]->generatorType == "TextGenerator" && texts[1]->name == "Text Animator" && texts[1]->textFound && texts[1]->text == "Resolume");
        CHECK(std::find(texts[0]->generatorParams.begin(), texts[0]->generatorParams.end(), "Size") != texts[0]->generatorParams.end());
        CHECK(std::find(texts[0]->generatorParams.begin(), texts[0]->generatorParams.end(), "Text") == texts[0]->generatorParams.end());
    }
    for (const ClipInfo& clip : old.clips) {
        if (clip.source == SourceKind::Generator && !isTextGenerator(clip.generatorType)) {
            CHECK(clip.generatorType == "WireGenerator" && !clip.textFound);
        }
    }
    const std::vector<ResolvedClip> resolved(old.clips.size());
    const auto noFile = [](const std::string&) { return -1; };
    {
        Report report;
        buildComposition(old, resolved, noFile, report, BuildOptions{});
        CHECK(report.textClipsHeldBack == 2 && report.clipsText == 0 && report.clipsGenerator == 1);
    }
    {
        Report report;
        BuildOptions options;
        options.applyApproximate = true;
        buildComposition(old, resolved, noFile, report, options);
        CHECK(report.clipsText == 2 && report.textClipsHeldBack == 0 && report.clipsGenerator == 1);
    }
    {
        Report report;
        BuildOptions options;
        options.applyApproximate = true;
        std::vector<std::string> asked;
        options.textClipFor = [&asked](const ClipInfo& clip) {
            asked.push_back(clip.text);
            return 7;
        };
        const nvj::Composition comp = buildComposition(old, resolved, noFile, report, options);
        CHECK(asked.size() == 2 && report.clipsText == 2);
        CHECK(comp.decks[0].layers[1].cells[1] == 7 && comp.decks[0].layers[1].cells[3] == 7);
        int textCells = 0;
        for (const CellResult& cell : report.cells) {
            if (cell.state == CellState::TextClip) {
                ++textCells;
                CHECK(cell.text == "Resolume" && !cell.notTakenOver.empty());
            }
        }
        CHECK(textCells == 2);
        const std::string json = reportJson(old, report, ReportContext{});
        CHECK(json.find("\"clipsText\": 2") != std::string::npos);
        CHECK(json.find("text generator, taken over as a text clip with its text only") != std::string::npos);
        const std::string textReport = reportText(old, report, ReportContext{});
        CHECK(textReport.find("text 'Resolume'; not taken over: Color, Size") != std::string::npos);
    }
    {
        Report report;
        BuildOptions options;
        options.applyApproximate = true;
        options.textClipFor = [](const ClipInfo&) { return -1; };
        buildComposition(old, resolved, noFile, report, options);
        CHECK(report.clipsText == 0 && report.clipsGenerator == 3);
    }
}

int main() {
    testXml();
    testRobustness();
    testDocument();
    testBlendNames();
    testFinder();
    testBuild();
    testInventory();
    testCellsAndClasses();
    testLinksAreNotMedia();
    testDedupe();
    testReportFiles();
    testBackups();
    testImportIsOneUndoStepAndSurvivesSaving();
    testRealFiles();
    testGroupEdges();
    testSameNameFiles();
    testPathForms();
    testExternalFiles();
    testPlaceholdersLabelsAndCollisions();
    testLongNamesAndLimits();
    testMergeDecks();
    testClipNamesSurviveSaving();
    testTransformIsReported();
    testAdapters();
    testChunkedCopy();
    testStagingTransaction();
    testTextGeneratorsBecomeTextClips();
    return testing::finish();
}
