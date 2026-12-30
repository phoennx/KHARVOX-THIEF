#pragma once
// Creates the game's large D3D12 upload heaps with write-back CPU pages, so
// native code that reads back its per-draw records is served from the cache.
void installCachedUploadHeaps();
