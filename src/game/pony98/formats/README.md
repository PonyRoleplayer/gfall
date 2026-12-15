# Pony98's formats

The game's own files, read: nothing yet. A reader goes here when Pony98 has a file of its own (a height map, a tile set, a model, a sound bank), as `src/game/<game>/formats/` (`docs/architecture.md`, The layers). It includes only the engine. Register a reader with the engine's loader registry (`loader_register`) when the engine is to call it by kind.
