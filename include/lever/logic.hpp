// Logic (L1 Theories, M0 Logic and sets): the vocabulary of results that may not be decided
// (charter §1, §2.1; design/decisions.md S14).
//
//   lever::tribool        true, false or lever::undecided, with the strong Kleene connectives
//   lever::undecidable    the exception thrown when an undecided result is read as a bool
#pragma once

#include <lever/logic/tribool.hpp>
#include <lever/logic/undecidable.hpp>
