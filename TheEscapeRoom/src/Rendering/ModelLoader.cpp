#include "ModelLoader.h"

#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include <filesystem>
#include <iostream>
#include <map>
#include <vector>

#include "stb_image.h"		// implementation is compiled in the engine's Texture.cpp

namespace {
	// halve an 8-bit image with a 2x2 box filter (odd edges clamp)
	void halve(std::vector<unsigned char>& pixels, int& w, int& h, int channels) {
		const int nw = (w > 1) ? w / 2 : 1;
		const int nh = (h > 1) ? h / 2 : 1;
		std::vector<unsigned char> out((size_t)nw * nh * channels);

		for (int y = 0; y < nh; y++) {
			const int y0 = (y * 2 < h) ? y * 2 : h - 1;
			const int y1 = (y * 2 + 1 < h) ? y * 2 + 1 : y0;
			for (int x = 0; x < nw; x++) {
				const int x0 = (x * 2 < w) ? x * 2 : w - 1;
				const int x1 = (x * 2 + 1 < w) ? x * 2 + 1 : x0;
				for (int c = 0; c < channels; c++) {
					int sum = pixels[((size_t)y0 * w + x0) * channels + c] + pixels[((size_t)y0 * w + x1) * channels + c] +
						pixels[((size_t)y1 * w + x0) * channels + c] + pixels[((size_t)y1 * w + x1) * channels + c];
					out[((size_t)y * nw + x) * channels + c] = (unsigned char)((sum + 2) / 4);
				}
			}
		}
		pixels.swap(out);
		w = nw;
		h = nh;
	}

	bool loadTexture(const std::string& file, int maxSize, Texture& out) {
		stbi_set_flip_vertically_on_load(false);	// Assimp already flips the UVs
		int w = 0, h = 0, n = 0;
		unsigned char* data = stbi_load(file.c_str(), &w, &h, &n, 0);
		if (!data) {
			std::cout << "[EscapeRoom] texture not loaded: " << file << std::endl;
			return false;
		}
		std::vector<unsigned char> pixels(data, data + (size_t)w * h * n);
		stbi_image_free(data);

		while (w > maxSize || h > maxSize)
			halve(pixels, w, h, n);

		GLenum format = GL_RGB;
		if (n == 1) format = GL_RED;
		else if (n == 2) format = GL_RG;
		else if (n == 4) format = GL_RGBA;

		out = Texture();
		out.path = file;
		out.type = aiTextureType_DIFFUSE;
		out.gammaCorrection = false;
		out.generate();
		glBindTexture(GL_TEXTURE_2D, out.id);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		glTexImage2D(GL_TEXTURE_2D, 0, format, w, h, 0, format, GL_UNSIGNED_BYTE, pixels.data());
		glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
		glGenerateMipmap(GL_TEXTURE_2D);
		Texture::setParams(GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR, GL_REPEAT, GL_REPEAT);
		glBindTexture(GL_TEXTURE_2D, 0);
		return true;
	}

	std::string diffusePath(const aiMaterial* material) {
		aiString p;
		if (material->GetTexture(aiTextureType_DIFFUSE, 0, &p) == AI_SUCCESS)
			return p.C_Str();
		if (material->GetTexture(aiTextureType_BASE_COLOR, 0, &p) == AI_SUCCESS)
			return p.C_Str();
		return std::string();
	}
}

bool ModelLoader::load(Model& model, const std::string& path, int maxTextureSize) {
	Assimp::Importer importer;
	const aiScene* scene = importer.ReadFile(path, aiProcess_Triangulate | aiProcess_FlipUVs |
		aiProcess_GenSmoothNormals | aiProcess_PreTransformVertices | aiProcess_JoinIdenticalVertices);

	if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !scene->mRootNode) {
		std::cout << "[EscapeRoom] could not load model '" << path << "': " << importer.GetErrorString() << std::endl;
		return false;
	}

	const std::filesystem::path dir = std::filesystem::path(path).parent_path();
	std::map<std::string, Texture> textures;	// one upload per image file

	for (unsigned int m = 0; m < scene->mNumMeshes; m++) {
		const aiMesh* mesh = scene->mMeshes[m];
		if (!(mesh->mPrimitiveTypes & aiPrimitiveType_TRIANGLE))
			continue;

		std::vector<Vertex> vertices;
		vertices.reserve(mesh->mNumVertices);
		for (unsigned int i = 0; i < mesh->mNumVertices; i++) {
			Vertex v;
			v.Position = glm::vec3(mesh->mVertices[i].x, mesh->mVertices[i].y, mesh->mVertices[i].z);
			v.Normal = mesh->mNormals ? glm::vec3(mesh->mNormals[i].x, mesh->mNormals[i].y, mesh->mNormals[i].z)
				: glm::vec3(0.0f, 1.0f, 0.0f);
			v.TexCoord = mesh->mTextureCoords[0] ? glm::vec2(mesh->mTextureCoords[0][i].x, mesh->mTextureCoords[0][i].y)
				: glm::vec2(0.0f);
			vertices.push_back(v);
		}

		std::vector<unsigned int> indices;
		indices.reserve((size_t)mesh->mNumFaces * 3);
		for (unsigned int f = 0; f < mesh->mNumFaces; f++) {
			const aiFace& face = mesh->mFaces[f];
			if (face.mNumIndices != 3)
				continue;		// stray points / lines
			indices.push_back(face.mIndices[0]);
			indices.push_back(face.mIndices[1]);
			indices.push_back(face.mIndices[2]);
		}
		if (indices.empty())
			continue;

		const aiMaterial* material = scene->mMaterials[mesh->mMaterialIndex];
		std::string tex = diffusePath(material);

		// external image files only (embedded "*0" textures fall back to the material colour)
		if (!tex.empty() && tex[0] != '*') {
			const std::string file = (dir / tex).string();
			auto it = textures.find(file);
			if (it == textures.end()) {
				Texture t;
				if (loadTexture(file, maxTextureSize, t))
					it = textures.emplace(file, t).first;
			}
			if (it != textures.end()) {
				model.meshes.push_back(Mesh(vertices, indices, std::vector<Texture>{ it->second }));
				continue;
			}
		}

		aiColor4D diffuse(0.6f, 0.6f, 0.6f, 1.0f);
		aiColor4D specular(0.2f, 0.2f, 0.2f, 1.0f);
		aiGetMaterialColor(material, AI_MATKEY_COLOR_DIFFUSE, &diffuse);
		aiGetMaterialColor(material, AI_MATKEY_COLOR_SPECULAR, &specular);
		model.meshes.push_back(Mesh(vertices, indices, diffuse, specular));
	}

	for (auto& kv : textures)
		model.textures_loaded.push_back(kv.second);

	return !model.meshes.empty();
}

void ModelLoader::releaseTextures(Model& model) {
	for (auto& t : model.textures_loaded)
		t.cleanup();
	model.textures_loaded.clear();
}
