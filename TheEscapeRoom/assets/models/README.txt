The furniture models used by The Escape Room live in the engine's folder, ..\..\..\src\assets\models,
and the post-build step copies them next to the executable (bin\x64\<Config>\assets\models):

    dining_chair_02_4k.gltf, industrial_storage_cart_4k.gltf, metal_jerrycan_green_4k.gltf,
    oil_tin_4k.gltf, wooden_broom_4k.gltf

Extra models for the game only can go in this folder (one folder per model); it is copied next to
the executable too. A model is loaded with its path relative to assets/models:

    replaceWithModel("cart_1", "industrial_storage_cart_4k.gltf/industrial_storage_cart_4k.gltf");

See README.md ("Imported models") and the place* helpers in Level.cpp.
Check each asset's licence before distributing the game.
