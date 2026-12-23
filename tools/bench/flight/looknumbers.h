// Every number of a look file, for the live HUD editor: `flbench core --numbers <look file's name>`, and through it the server's
// /api/places and /api/placeset with a part (placeset.cpp). The list is the reader's own: it is asked (h2_lookfile.h kAsk) for the
// part's rows, each row's fields - name, kind, unit, range, words - and their values with the draft's lines over the shipped
// file and without them ("approved"); nothing here knows a field's name.
#pragma once
#include "scene.h"

#include <string>

namespace flight
{
// One JSON object: "ok", "part", "look", "note", "file", "ids" (the first cells that make two lines of a row the same line; 0:
// all of them) and "groups", each {"cells": [<its row and what names it>], "whole": false - each field a line of its own,
// <cells> <field> <value> [<floor>] - or true - the fields one line's cells after <cells> -, "fixed": true (a line no draft can
// replace: it has no name), "fields": [{"name", "kind": number | whole | word | flag | text, "unit", "lo", "hi", "above",
// "even", "words": [...], "value", "approved", "floor", "approvedFloor" (one that has a floor), "says" (a cell its part reads
// by hand: the refusal's own words)}]}
bool NumbersJson(const Ask& a, const std::string& part, std::string& json, std::string& why);
} // namespace flight
