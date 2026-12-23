#pragma once

#include "control/event_graph.hpp"
#include "core/composition_shape.hpp"
#include "core/dj_show.hpp"
#include "core/show_timeline.hpp"

namespace nvj {

bool renumberTimeline(TimelineDoc& doc, const ShapeChange& change);
bool renumberEvents(EventGraph& graph, const ShapeChange& change);
bool renumberDjLibrary(DjLibrary& library, const ShapeChange& change);

}
