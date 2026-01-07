# silly
Collection of random experiments/simulations written in plain C.

## Notes
Weird shenanigans with function tables are there so I won't need to keep static table of pointers for each sim entry.
It just tracks each entry that declared `*_init()` function and pulls function pointers if needed.
