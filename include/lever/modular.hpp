// Modular arithmetic (L3, M2): lever::modular<n>, ℤ/nℤ for a modulus known at compile time, a field
// when n is prime (lever::is_prime, decided exactly); lever::crt, the Chinese remainders
// (design/decisions.md S43).
#pragma once

#include <lever/modular/crt.hpp>
#include <lever/modular/modular.hpp>
#include <lever/modular/prime.hpp>
