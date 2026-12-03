#ifndef ESCAPE_MODELLOADER_H
#define ESCAPE_MODELLOADER_H

#include <string>

#include "graphics/model.h"		// engine Model / Mesh / Texture

/*
	Fills an engine Model from a model file (glTF, OBJ, FBX... via Assimp), for the game's
	imported furniture. It produces the same engine Meshes the engine's Model::loadModel does,
	with three differences that matter for the Poly Haven 4k assets:

	  - node transforms are baked into the vertices, so glTF scenes appear as authored
	    (Y-up, metres) without per-model correction;
	  - each texture image is decoded and uploaded once per model, even when several meshes
	    share a material (the jerrycan has five meshes on one 4k material);
	  - textures are box-filtered down to at most `maxTextureSize`, so a 4096^2 map costs
	    ~4 MB of video memory instead of ~85 MB.

	Only the diffuse / base colour map is used (the room shader has no normal or ORM inputs).
*/
namespace ModelLoader {
	bool load(Model& model, const std::string& path, int maxTextureSize = 1024);

	// delete the GL textures a Model loaded with load() owns
	void releaseTextures(Model& model);
}

#endif // !ESCAPE_MODELLOADER_H
