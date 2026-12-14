# Generators (substrate): the bit sources of randomness. Philox4x64 is counter-based, seekable
# and split into substreams indexed by the identity of the variables (charter R2); SplitMix64,
# xoshiro256++ and PCG64 serve sequential use. Uses big_integers's portable double-word product.
lever_add_library(generators DOMAIN probability STRATUM substrate DEPENDS big_integers)
