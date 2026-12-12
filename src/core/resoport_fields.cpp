#include "core/resoport_fields.hpp"
#include "core/float_chars.hpp"

#include "core/resoport.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <unordered_map>
#include <unordered_set>

namespace nvj::resoport {

namespace {

const std::string kBlank;

const std::string& attrOf(const XmlDocument& xml, int node, const char* name) {
    if (node < 0) {
        return kBlank;
    }
    const std::string* value = xml.nodes[static_cast<size_t>(node)].attribute(name);
    return value ? *value : kBlank;
}

int childOf(const XmlDocument& xml, int node, const char* tag) {
    if (node < 0) {
        return -1;
    }
    for (int item : xml.nodes[static_cast<size_t>(node)].children) {
        if (xml.nodes[static_cast<size_t>(item)].tag == tag) {
            return item;
        }
    }
    return -1;
}

bool parseNumber(const std::string& text, double& value) {
    if (text.empty()) {
        return false;
    }
    double parsed = 0.0;
    const auto result = floatFromChars(text.data(), text.data() + text.size(), parsed);
    if (result.ec != std::errc() || result.ptr != text.data() + text.size() || !std::isfinite(parsed)) {
        return false;
    }
    value = parsed;
    return true;
}

std::string shortText(const std::string& text) {
    std::string out;
    for (unsigned char c : text) {
        if (c >= 0x20 && c != 0x7F) {
            out.push_back(static_cast<char>(c));
        }
        if (out.size() >= 40) {
            out += "...";
            break;
        }
    }
    return out;
}

std::string numberText(double value) {
    char buffer[40];
    std::snprintf(buffer, sizeof(buffer), "%.10g", value);
    return buffer;
}

bool animatedIn(const XmlDocument& xml, int node) {
    for (int item : xml.nodes[static_cast<size_t>(node)].children) {
        if (xml.nodes[static_cast<size_t>(item)].tag != "PhaseSourceStatic") {
            return true;
        }
    }
    return false;
}

FieldValue readParam(const XmlDocument& xml, int node, ScopeFields& scope, const std::string& name, double fallbackDefault) {
    FieldValue out;
    out.defaultValue = fallbackDefault;
    double fileDefault = 0.0;
    if (parseNumber(attrOf(xml, node, "default"), fileDefault)) {
        out.defaultValue = fileDefault;
    }
    const std::string* value = xml.nodes[static_cast<size_t>(node)].attribute("value");
    if (value == nullptr) {
        return out;
    }
    out.present = true;
    out.value = out.defaultValue;
    if (!parseNumber(*value, out.value)) {
        out.invalid = true;
        out.value = out.defaultValue;
        scope.invalid.emplace_back(name, shortText(*value));
    }
    out.animated = animatedIn(xml, node);
    return out;
}

struct TransformSlot {
    const char* id;
    FieldValue TransformFields::*member;
    double fallbackDefault;
};

const std::array<TransformSlot, 7>& transformSlots() {
    static const std::array<TransformSlot, 7> slots = {{
        {"transform.position_x", &TransformFields::positionX, 0.0},
        {"transform.position_y", &TransformFields::positionY, 0.0},
        {"transform.scale", &TransformFields::scale, 100.0},
        {"transform.rotation_z", &TransformFields::rotationZ, 0.0},
        {"transform.anchor_x", &TransformFields::anchorX, 0.0},
        {"transform.anchor_y", &TransformFields::anchorY, 0.0},
        {"transform.anchor_z", &TransformFields::anchorZ, 0.0},
    }};
    return slots;
}

void readTransformPass(const XmlDocument& xml, int pass, ScopeFields& scope) {
    const int params = childOf(xml, pass, "Params");
    if (params < 0) {
        return;
    }
    for (int item : xml.nodes[static_cast<size_t>(params)].children) {
        if (xml.nodes[static_cast<size_t>(item)].tag != "ParamRange") {
            continue;
        }
        const std::string& name = attrOf(xml, item, "name");
        for (const TransformSlot& slot : transformSlots()) {
            FieldValue& target = scope.transform.*(slot.member);
            if (name == mappingRow(slot.id).xmlName && !target.present) {
                target = readParam(xml, item, scope, name, slot.fallbackDefault);
            }
        }
    }
}

void readRange(const XmlDocument& xml, int node, ScopeFields& scope, const std::string& name, FieldValue& low, FieldValue& high) {
    double a = 0.0;
    double b = 0.0;
    const bool okLow = parseNumber(attrOf(xml, node, "min"), a);
    const bool okHigh = parseNumber(attrOf(xml, node, "max"), b);
    low.present = true;
    high.present = true;
    if (!okLow || !okHigh) {
        low.invalid = true;
        high.invalid = true;
        scope.invalid.emplace_back(name, shortText(attrOf(xml, node, "min") + " " + attrOf(xml, node, "max")));
        return;
    }
    low.value = a;
    high.value = b;
}

void readTransport(const XmlDocument& xml, int clip, ScopeFields& scope) {
    TransportFields& out = scope.transport;
    const int clipParams = childOf(xml, clip, "Params");
    if (clipParams >= 0) {
        for (int item : xml.nodes[static_cast<size_t>(clipParams)].children) {
            if (xml.nodes[static_cast<size_t>(item)].tag == "ParamChoice" && attrOf(xml, item, "name") == mappingRow("transport.type").xmlName) {
                out.type = readParam(xml, item, scope, attrOf(xml, item, "name"), 0.0);
            }
        }
    }
    const int transport = childOf(xml, clip, "Transport");
    const int params = childOf(xml, transport, "Params");
    if (params >= 0) {
        for (int position : xml.nodes[static_cast<size_t>(params)].children) {
            if (xml.nodes[static_cast<size_t>(position)].tag != "ParamRange" || attrOf(xml, position, "name") != "Position") {
                continue;
            }
            for (int item : xml.nodes[static_cast<size_t>(position)].children) {
                const std::string& tag = xml.nodes[static_cast<size_t>(item)].tag;
                const std::string& name = attrOf(xml, item, "name");
                if (tag == "ValueRange" && name == mappingRow("transport.range").xmlName) {
                    readRange(xml, item, scope, name, out.rangeMin, out.rangeMax);
                } else if (tag == "ValueRange" && name == mappingRow("transport.start_stop").xmlName) {
                    readRange(xml, item, scope, name, out.startMin, out.startMax);
                } else if (tag == "PhaseSourceTransportTimeline") {
                    const int timeline = childOf(xml, item, "Params");
                    if (timeline < 0) {
                        continue;
                    }
                    for (int param : xml.nodes[static_cast<size_t>(timeline)].children) {
                        const std::string& paramName = attrOf(xml, param, "name");
                        if (xml.nodes[static_cast<size_t>(param)].tag != "Param") {
                            continue;
                        }
                        if (paramName == mappingRow("transport.tempo_synced").xmlName) {
                            out.tempoSynced = readParam(xml, param, scope, paramName, 0.0);
                        } else if (paramName == mappingRow("transport.duration_scalable").xmlName) {
                            out.durationScalable = readParam(xml, param, scope, paramName, 1.0);
                        }
                    }
                }
            }
        }
    }
    out.present = out.type.present || out.rangeMin.present || out.startMin.present || out.tempoSynced.present || out.durationScalable.present;
}

bool wrappedPass(const XmlDocument& xml, int pass) {
    if (attrOf(xml, pass, "dwType") == "Effect") {
        return true;
    }
    const int parent = xml.nodes[static_cast<size_t>(pass)].parent;
    return parent >= 0 && attrOf(xml, parent, "type") == "DryWetEffect";
}

int scopeRank(unsigned scope) {
    switch (scope) {
    case kScopeComposition:
        return 0;
    case kScopeGroup:
        return 1;
    case kScopeLayer:
        return 2;
    default:
        return 3;
    }
}

}

const char* scopeName(unsigned scope) {
    switch (scope) {
    case kScopeComposition:
        return "composition";
    case kScopeGroup:
        return "layer group";
    case kScopeLayer:
        return "layer";
    case kScopeClip:
        return "clip";
    default:
        return "unknown";
    }
}

const char* fieldOutcomeName(FieldOutcome outcome) {
    switch (outcome) {
    case FieldOutcome::Applied:
        return "taken over";
    case FieldOutcome::NotApplied:
        return "not taken over";
    case FieldOutcome::Unsupported:
        return "not supported";
    case FieldOutcome::Discarded:
        return "left out with its owner";
    }
    return "not supported";
}

void readFields(const XmlDocument& xml, Document& doc) {
    doc.fields.clear();
    doc.fieldScopesDropped = 0;
    doc.fieldPassesUnattached = 0;
    std::unordered_map<int, int> clipOfNode;
    std::unordered_map<int, int> layerOfNode;
    std::unordered_map<int, int> groupOfNode;
    for (size_t i = 0; i < doc.clips.size(); ++i) {
        if (doc.clips[i].xmlNode >= 0) {
            clipOfNode[doc.clips[i].xmlNode] = static_cast<int>(i);
        }
    }
    for (size_t i = 0; i < doc.layers.size(); ++i) {
        if (doc.layers[i].xmlNode >= 0) {
            layerOfNode[doc.layers[i].xmlNode] = static_cast<int>(i);
        }
    }
    for (size_t i = 0; i < doc.groups.size(); ++i) {
        if (doc.groups[i].xmlNode >= 0) {
            groupOfNode[doc.groups[i].xmlNode] = static_cast<int>(i);
        }
    }
    std::unordered_map<int, size_t> slotOfNode;
    std::unordered_set<int> droppedOwners;
    const auto slotFor = [&](int owner) -> ScopeFields* {
        const auto known = slotOfNode.find(owner);
        if (known != slotOfNode.end()) {
            return &doc.fields[known->second];
        }
        ScopeFields scope;
        if (owner == 0) {
            scope.scope = kScopeComposition;
        } else if (clipOfNode.count(owner) > 0) {
            const int ordinal = clipOfNode[owner];
            const ClipInfo& clip = doc.clips[static_cast<size_t>(ordinal)];
            scope.scope = kScopeClip;
            scope.clipOrdinal = ordinal;
            scope.deck = clip.deck;
            scope.layer = clip.layer;
            scope.column = clip.column;
        } else if (layerOfNode.count(owner) > 0) {
            scope.scope = kScopeLayer;
            scope.layer = doc.layers[static_cast<size_t>(layerOfNode[owner])].index;
        } else if (groupOfNode.count(owner) > 0) {
            scope.scope = kScopeGroup;
            scope.group = groupOfNode[owner];
        } else {
            return nullptr;
        }
        if (doc.fields.size() >= kMaxFieldScopes) {
            if (droppedOwners.insert(owner).second) {
                ++doc.fieldScopesDropped;
            }
            return nullptr;
        }
        slotOfNode[owner] = doc.fields.size();
        doc.fields.push_back(std::move(scope));
        return &doc.fields.back();
    };

    const std::string builtinType = "TransformEffect";
    for (size_t i = 1; i < xml.nodes.size(); ++i) {
        const XmlNode& node = xml.nodes[i];
        if (node.tag != "RenderPass" || attrOf(xml, static_cast<int>(i), "baseType") != "Effect" || attrOf(xml, static_cast<int>(i), "type") != builtinType) {
            continue;
        }
        int owner = node.parent;
        while (owner > 0) {
            const std::string& tag = xml.nodes[static_cast<size_t>(owner)].tag;
            if (tag == "Clip" || tag == "Layer" || tag == "Group") {
                break;
            }
            owner = xml.nodes[static_cast<size_t>(owner)].parent;
        }
        owner = std::max(owner, 0);
        ScopeFields* scope = slotFor(owner);
        if (scope == nullptr) {
            if (droppedOwners.count(owner) == 0) {
                ++doc.fieldPassesUnattached;
            }
            continue;
        }
        if (wrappedPass(xml, static_cast<int>(i))) {
            ++scope->insertedPasses;
            continue;
        }
        ++scope->builtinPasses;
        if (scope->builtinPasses == 1) {
            readTransformPass(xml, static_cast<int>(i), *scope);
        }
    }
    for (size_t i = 0; i < doc.clips.size(); ++i) {
        const int node = doc.clips[i].xmlNode;
        if (node < 0) {
            continue;
        }
        ScopeFields probe;
        readTransport(xml, node, probe);
        if (!probe.transport.present) {
            continue;
        }
        ScopeFields* scope = slotFor(node);
        if (scope == nullptr) {
            continue;
        }
        scope->transport = probe.transport;
        for (auto& item : probe.invalid) {
            scope->invalid.push_back(std::move(item));
        }
    }
    std::stable_sort(doc.fields.begin(), doc.fields.end(), [](const ScopeFields& a, const ScopeFields& b) {
        if (scopeRank(a.scope) != scopeRank(b.scope)) {
            return scopeRank(a.scope) < scopeRank(b.scope);
        }
        if (a.deck != b.deck) {
            return a.deck < b.deck;
        }
        if (a.layer != b.layer) {
            return a.layer < b.layer;
        }
        if (a.column != b.column) {
            return a.column < b.column;
        }
        return a.group < b.group;
    });
}

namespace {

bool neutral(const FieldValue& value) {
    return std::fabs(value.value - value.defaultValue) <= 1e-9;
}

std::string unitValue(const MappingRow& row, double value) {
    const std::string unit = row.unit;
    if (unit == "px") {
        return numberText(value) + " px";
    }
    if (unit == "percent") {
        return numberText(value) + " percent";
    }
    return numberText(value);
}

struct Place {
    bool placed = true;
    std::string why;
};

Place placeOf(const ScopeFields& scope, const FieldBuild& build) {
    Place place;
    if (scope.scope == kScopeLayer && (scope.layer < 0 || scope.layer >= kLayerCount)) {
        place.placed = false;
        place.why = "NyrexVJ has 16 layers, this layer is not in the composition";
    } else if (scope.scope == kScopeGroup && (scope.group < 0 || scope.group >= kGroupCount || !build.groupTaken[static_cast<size_t>(scope.group)])) {
        place.placed = false;
        place.why = "this layer group is not one of the groups NyrexVJ took over";
    } else if (scope.scope == kScopeClip && (scope.clipOrdinal < 0 || static_cast<size_t>(scope.clipOrdinal) >= build.clipPlaced.size() || build.clipPlaced[static_cast<size_t>(scope.clipOrdinal)] == 0)) {
        place.placed = false;
        place.why = "the clip is not in the composition, so its values have nothing to act on";
    }
    return place;
}

void record(Report& report, FieldResult&& result) {
    ++report.fieldsTotal;
    if (report.fields.size() < kMaxFieldEntries) {
        report.fields.push_back(std::move(result));
    }
}

FieldResult resultFor(const ScopeFields& scope, const MappingRow& row) {
    FieldResult out;
    out.scope = scope.scope;
    out.deck = scope.deck;
    out.layer = scope.layer;
    out.column = scope.column;
    out.group = scope.group;
    out.id = row.id;
    out.name = row.xmlName;
    out.accuracy = row.accuracy;
    return out;
}

std::string xText(double x) {
    return "x = " + numberText(x);
}

struct Decision {
    bool apply = false;
    float x = 0.0f;
    float scale = 1.0f;
    bool setX = false;
    bool setScale = false;
};

void evaluateTransform(const ScopeFields& scope, const Place& place, double width, const FieldBuild& build, Report& report, Decision& decision) {
    FieldCounts& counts = report.fieldCounts;
    bool blocked = false;
    for (const TransformSlot& slot : transformSlots()) {
        const FieldValue& value = scope.transform.*(slot.member);
        if (value.present && !value.invalid && !neutral(value) && mappingRow(slot.id).accuracy == MapAccuracy::NotSupported) {
            blocked = true;
        }
    }
    for (const TransformSlot& slot : transformSlots()) {
        const FieldValue& value = scope.transform.*(slot.member);
        if (!value.present) {
            continue;
        }
        const MappingRow& row = mappingRow(slot.id);
        FieldResult result = resultFor(scope, row);
        if (value.invalid) {
            ++counts.invalid;
            result.value = "not a number";
            result.outcome = FieldOutcome::NotApplied;
            result.reason = "the value is not a number, the default of the file is kept";
            record(report, std::move(result));
            continue;
        }
        if (neutral(value)) {
            ++counts.neutral;
            continue;
        }
        result.value = unitValue(row, value.value);
        if (!place.placed) {
            ++counts.discarded;
            result.outcome = FieldOutcome::Discarded;
            result.reason = place.why;
            record(report, std::move(result));
            continue;
        }
        if (value.animated) {
            ++counts.animated;
            ++counts.notApplied;
            result.outcome = FieldOutcome::NotApplied;
            result.reason = "the value is animated in the file, animations are not imported";
            record(report, std::move(result));
            continue;
        }
        if (row.accuracy == MapAccuracy::NotSupported) {
            ++counts.unsupportedTransform;
            result.outcome = FieldOutcome::Unsupported;
            result.reason = row.reason;
            record(report, std::move(result));
            continue;
        }
        result.outcome = FieldOutcome::NotApplied;
        if (!build.applyApproximate) {
            ++counts.notApplied;
            ++counts.switchedOff;
            result.reason = "approximate values are switched off";
            record(report, std::move(result));
            continue;
        }
        if (blocked) {
            ++counts.notApplied;
            ++counts.heldBack;
            result.reason = "Position Y, rotation or an anchor of the same transform is set and their meaning is not verified, so the result would not match";
            record(report, std::move(result));
            continue;
        }
        if (std::string(slot.id) == "transform.position_x") {
            if (width <= 0.0) {
                ++counts.notApplied;
                result.reason = "the size of the composition is not in the file";
                record(report, std::move(result));
                continue;
            }
            const double wanted = value.value / width;
            const double limited = std::clamp(wanted, -static_cast<double>(kTransformMaxShift), static_cast<double>(kTransformMaxShift));
            decision.x = static_cast<float>(limited);
            decision.setX = true;
            result.target = xText(limited);
            if (limited != wanted) {
                ++counts.clamped;
                result.reason = "clamped, NyrexVJ moves a picture by at most 200 percent";
            }
        } else {
            if (value.value <= 0.0) {
                ++counts.notApplied;
                result.reason = "a scale of zero or below is not taken over";
                record(report, std::move(result));
                continue;
            }
            const double wanted = value.value / 100.0;
            const double limited = std::clamp(wanted, static_cast<double>(kTransformMinScale), static_cast<double>(kTransformMaxScale));
            decision.scale = static_cast<float>(limited);
            decision.setScale = true;
            result.target = "scale = " + numberText(limited);
            if (limited != wanted) {
                ++counts.clamped;
                result.reason = "clamped, NyrexVJ scales between 0.05 and 8";
            }
        }
        ++counts.applied;
        result.outcome = FieldOutcome::Applied;
        decision.apply = true;
        record(report, std::move(result));
    }
}

void evaluateTransport(const ScopeFields& scope, const Place& place, Report& report) {
    FieldCounts& counts = report.fieldCounts;
    const TransportFields& t = scope.transport;
    const auto note = [&](const char* id, const std::string& text) {
        const MappingRow& row = mappingRow(id);
        FieldResult result = resultFor(scope, row);
        result.value = text;
        if (place.placed) {
            ++counts.unsupportedTransport;
            result.outcome = FieldOutcome::Unsupported;
            result.reason = row.reason;
        } else {
            ++counts.discarded;
            result.outcome = FieldOutcome::Discarded;
            result.reason = place.why;
        }
        record(report, std::move(result));
    };
    const auto flagged = [&](const FieldValue& value, const char* id) {
        if (!value.present) {
            return;
        }
        if (value.invalid) {
            ++counts.invalid;
            return;
        }
        if (neutral(value)) {
            ++counts.neutral;
            return;
        }
        note(id, numberText(value.value));
    };
    flagged(t.type, "transport.type");
    flagged(t.tempoSynced, "transport.tempo_synced");
    flagged(t.durationScalable, "transport.duration_scalable");
    if (t.startMin.present && !t.startMin.invalid) {
        const bool full = t.rangeMin.present && !t.rangeMin.invalid && std::fabs(t.startMin.value - t.rangeMin.value) <= 1e-9 && std::fabs(t.startMax.value - t.rangeMax.value) <= 1e-9;
        if (full) {
            ++counts.neutral;
        } else {
            std::string text = "start " + numberText(t.startMin.value) + ", stop " + numberText(t.startMax.value);
            if (t.rangeMin.present && !t.rangeMin.invalid) {
                text += ", range " + numberText(t.rangeMin.value) + " to " + numberText(t.rangeMax.value);
            }
            note("transport.start_stop", text);
        }
    } else if (t.startMin.invalid) {
        ++counts.invalid;
    }
}

}

void applyFields(const Document& doc, const FieldBuild& build, std::vector<DeckData>& decks, Report& report) {
    report.fieldCounts = FieldCounts{};
    report.fields.clear();
    report.fieldsTotal = 0;
    report.approximateRequested = build.applyApproximate;
    FieldCounts& counts = report.fieldCounts;
    counts.passesUnattached = doc.fieldPassesUnattached;
    const double width = static_cast<double>(doc.width);
    for (const ScopeFields& scope : doc.fields) {
        const Place place = placeOf(scope, build);
        counts.passesBuiltin += scope.builtinPasses;
        counts.passesInserted += scope.insertedPasses;
        for (const auto& item : scope.invalid) {
            FieldResult result;
            result.scope = scope.scope;
            result.deck = scope.deck;
            result.layer = scope.layer;
            result.column = scope.column;
            result.group = scope.group;
            result.id = "invalid";
            result.name = item.first;
            result.value = item.second;
            result.outcome = FieldOutcome::NotApplied;
            result.reason = "the value is not a number and was not used";
            record(report, std::move(result));
        }
        if (scope.insertedPasses > 0) {
            const MappingRow& row = mappingRow("transform.inserted");
            FieldResult result = resultFor(scope, row);
            result.name = "Transform inserted as an effect";
            result.value = std::to_string(scope.insertedPasses) + (scope.insertedPasses == 1 ? " pass" : " passes");
            result.outcome = place.placed ? FieldOutcome::Unsupported : FieldOutcome::Discarded;
            result.reason = place.placed ? row.reason : place.why;
            record(report, std::move(result));
        }
        if (scope.builtinPasses > 0) {
            bool any = false;
            for (const TransformSlot& slot : transformSlots()) {
                any = any || (scope.transform.*(slot.member)).present;
            }
            if (!any) {
                ++counts.passesEmpty;
            }
        }
        Decision decision;
        evaluateTransform(scope, place, width, build, report, decision);
        if (scope.scope == kScopeClip && scope.transport.present) {
            evaluateTransport(scope, place, report);
        }
        if (!decision.apply || !place.placed) {
            continue;
        }
        const auto write = [&decision](Transform& transform) {
            if (decision.setX) {
                transform.x = decision.x;
            }
            if (decision.setScale) {
                transform.scaleX = decision.scale;
                transform.scaleY = decision.scale;
            }
        };
        if (scope.scope == kScopeClip) {
            if (scope.deck >= 0 && scope.deck < kDeckCount && scope.layer >= 0 && scope.layer < kLayerCount && scope.column >= 0 && scope.column < kColumnCount) {
                write(decks[static_cast<size_t>(scope.deck)].layers[static_cast<size_t>(scope.layer)].clipTransform[static_cast<size_t>(scope.column)]);
            }
            continue;
        }
        for (DeckData& deck : decks) {
            if (scope.scope == kScopeComposition) {
                write(deck.master.transform);
            } else if (scope.scope == kScopeGroup) {
                write(deck.groups[static_cast<size_t>(scope.group)].transform);
            } else {
                write(deck.layers[static_cast<size_t>(scope.layer)].transform);
            }
        }
    }
}

void appendFieldClasses(const Document& doc, const Report& report, std::vector<Classification>& out) {
    const FieldCounts& c = report.fieldCounts;
    const auto add = [&out](const char* object, Fidelity fidelity, int count, const char* reason) {
        if (count > 0) {
            out.push_back(Classification{object, fidelity, count, reason});
        }
    };
    add("transform values (Position X and scale)", Fidelity::Approximate, c.applied, "taken over because approximate values were switched on; the length the position is measured against and the size the scale refers to are not verified");
    add("transform values (Position X and scale)", Fidelity::NotSupported, c.notApplied, "not taken over: approximate values are switched off, or the same transform sets Position Y, a rotation or an anchor whose meaning is not verified, or the value is animated or not a number; the values are in the report");
    add("transform values (Position Y, rotation, anchor)", Fidelity::NotSupported, c.unsupportedTransform, "the direction of Y, the turn of the rotation and the anchor model cannot be told from the files without a picture from Resolume; the values are in the report");
    add("transform passes inserted into the effect list", Fidelity::NotSupported, c.passesInserted, "they are effects, not the transform of the clip or layer, and belong to the effect mapping; they are listed in the report and never added to the built-in transform");
    add("clip transport values (type, start and stop, tempo sync, duration)", Fidelity::NotSupported, c.unsupportedTransport, "what the values mean in NyrexVJ is not verified with real files; the values are in the report");
    add("transform and transport values of clips and groups that are not in the composition", Fidelity::NotSupported, c.discarded, "they were left out together with their owner");
    add("transform passes that could not be attached to a clip, layer or group", Fidelity::NotSupported, c.passesUnattached + static_cast<int>(doc.fieldScopesDropped), "the owner of the pass is not in the composition");
    int none = 0;
    for (const MappingRow& row : mappingRows()) {
        if (std::string(row.evidence) == "none") {
            ++none;
        }
    }
    add("settings that have no field in the files (loop, speed, reverse, quantize, trigger, fit, clip opacity, clip blend)", Fidelity::NotSupported, none, "nothing was read for them and nothing is guessed");
}

nlohmann::json fieldsJson(const Document& doc, const Report& report) {
    nlohmann::json root;
    const auto one = [](int value) { return value < 0 ? -1 : value + 1; };
    root["mappingVersion"] = 1;
    root["approximateRequested"] = report.approximateRequested;
    const FieldCounts& c = report.fieldCounts;
    nlohmann::json counts;
    counts["applied"] = c.applied;
    counts["notApplied"] = c.notApplied;
    counts["unsupportedTransform"] = c.unsupportedTransform;
    counts["unsupportedTransport"] = c.unsupportedTransport;
    counts["discarded"] = c.discarded;
    counts["neutral"] = c.neutral;
    counts["invalid"] = c.invalid;
    counts["animated"] = c.animated;
    counts["clamped"] = c.clamped;
    counts["switchedOff"] = c.switchedOff;
    counts["heldBack"] = c.heldBack;
    counts["passesBuiltin"] = c.passesBuiltin;
    counts["passesInserted"] = c.passesInserted;
    counts["passesEmpty"] = c.passesEmpty;
    counts["passesUnattached"] = c.passesUnattached;
    counts["scopesDropped"] = doc.fieldScopesDropped;
    root["counts"] = std::move(counts);

    nlohmann::json entries = nlohmann::json::array();
    for (const FieldResult& result : report.fields) {
        nlohmann::json entry;
        entry["scope"] = scopeName(result.scope);
        entry["deck"] = one(result.deck);
        entry["layer"] = one(result.layer);
        entry["column"] = one(result.column);
        entry["group"] = one(result.group);
        entry["id"] = result.id;
        entry["name"] = result.name;
        entry["value"] = result.value;
        if (!result.target.empty()) {
            entry["target"] = result.target;
        }
        entry["accuracy"] = accuracyName(result.accuracy);
        entry["outcome"] = fieldOutcomeName(result.outcome);
        if (!result.reason.empty()) {
            entry["reason"] = result.reason;
        }
        entries.push_back(std::move(entry));
    }
    root["entries"] = std::move(entries);
    root["total"] = report.fieldsTotal;
    root["listed"] = report.fields.size();

    nlohmann::json scopes = nlohmann::json::array();
    const auto valueJson = [](const FieldValue& value) {
        nlohmann::json node;
        node["value"] = value.value;
        node["default"] = value.defaultValue;
        if (value.animated) {
            node["animated"] = true;
        }
        if (value.invalid) {
            node["invalid"] = true;
        }
        return node;
    };
    for (const ScopeFields& scope : doc.fields) {
        nlohmann::json entry;
        entry["scope"] = scopeName(scope.scope);
        entry["deck"] = one(scope.deck);
        entry["layer"] = one(scope.layer);
        entry["column"] = one(scope.column);
        entry["group"] = one(scope.group);
        entry["builtinPasses"] = scope.builtinPasses;
        entry["insertedPasses"] = scope.insertedPasses;
        nlohmann::json transform = nlohmann::json::object();
        for (const TransformSlot& slot : transformSlots()) {
            const FieldValue& value = scope.transform.*(slot.member);
            if (value.present) {
                transform[mappingRow(slot.id).xmlName] = valueJson(value);
            }
        }
        entry["transform"] = std::move(transform);
        if (scope.transport.present) {
            nlohmann::json transport = nlohmann::json::object();
            const TransportFields& t = scope.transport;
            if (t.type.present) {
                transport[mappingRow("transport.type").xmlName] = valueJson(t.type);
            }
            if (t.rangeMin.present) {
                transport[mappingRow("transport.range").xmlName] = {{"min", t.rangeMin.value}, {"max", t.rangeMax.value}};
            }
            if (t.startMin.present) {
                transport[mappingRow("transport.start_stop").xmlName] = {{"min", t.startMin.value}, {"max", t.startMax.value}};
            }
            if (t.tempoSynced.present) {
                transport[mappingRow("transport.tempo_synced").xmlName] = valueJson(t.tempoSynced);
            }
            if (t.durationScalable.present) {
                transport[mappingRow("transport.duration_scalable").xmlName] = valueJson(t.durationScalable);
            }
            entry["transport"] = std::move(transport);
        }
        scopes.push_back(std::move(entry));
    }
    root["scopes"] = std::move(scopes);

    nlohmann::json absent = nlohmann::json::array();
    for (const MappingRow& row : mappingRows()) {
        if (std::string(row.evidence) == "none") {
            absent.push_back({{"id", row.id}, {"target", row.target}, {"reason", row.reason}});
        }
    }
    root["notInFiles"] = std::move(absent);
    return root;
}

std::string fieldLine(const FieldResult& result) {
    std::string where = scopeName(result.scope);
    if (result.scope == kScopeGroup) {
        where += " " + std::to_string(result.group + 1);
    } else if (result.scope == kScopeLayer) {
        where += " " + std::to_string(result.layer + 1);
    } else if (result.scope == kScopeClip) {
        where += " deck " + std::to_string(result.deck + 1) + ", layer " + std::to_string(result.layer + 1) + ", column " + std::to_string(result.column + 1);
    }
    std::string out = where + ": " + result.name + " = " + result.value + ", " + accuracyName(result.accuracy);
    if (result.outcome != FieldOutcome::Unsupported) {
        out += std::string(", ") + fieldOutcomeName(result.outcome);
    }
    if (!result.target.empty()) {
        out += " as " + result.target;
    }
    if (!result.reason.empty()) {
        out += " (" + result.reason + ")";
    }
    return out;
}

std::string fieldsText(const Document& doc, const Report& report) {
    std::string out;
    out += "\nTransform and transport values (" + std::to_string(report.fieldsTotal) + " found, " + std::to_string(report.fields.size()) + " listed, approximate values " + (report.approximateRequested ? "switched on" : "switched off") + ")\n";
    for (const FieldResult& result : report.fields) {
        out += "- " + fieldLine(result) + "\n";
    }
    out += "Neutral values (equal to the default of the file): " + std::to_string(report.fieldCounts.neutral) + ". Transform passes: " + std::to_string(report.fieldCounts.passesBuiltin) + " built in, " + std::to_string(report.fieldCounts.passesInserted) + " inserted into the effect list, " + std::to_string(report.fieldCounts.passesEmpty) + " without values";
    if (doc.fieldScopesDropped > 0 || report.fieldCounts.passesUnattached > 0) {
        out += ", " + std::to_string(report.fieldCounts.passesUnattached + static_cast<int>(doc.fieldScopesDropped)) + " that could not be attached";
    }
    out += "\n";
    out += "No field in the files, so nothing was read or guessed:";
    bool first = true;
    for (const MappingRow& row : mappingRows()) {
        if (std::string(row.evidence) == "none") {
            out += std::string(first ? " " : ", ") + row.id;
            first = false;
        }
    }
    out += "\n";
    return out;
}

}
