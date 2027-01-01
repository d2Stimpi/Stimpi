#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Utils/FilePath.h"

#include "Stimpi/Scene/Scene.h"

namespace Stimpi
{
	using OnSceneChangedListener = std::function<void(void)>;
	using OnScenePreloadListener = std::function<void(std::shared_ptr<Scene>)>;

	class ST_API SceneManager
	{
	public: 
		SceneManager();
		~SceneManager();

		static SceneManager* Instance();

		void SetActiveScene(Scene* scene) { m_ActiveScene.reset(scene); }
		Scene* GetActiveScene() { return m_ActiveScene.get(); }
		std::shared_ptr<Scene> GetActiveSceneRef() { return m_ActiveScene; }

		FilePath GetActiveScenePath() { return m_ActiveScenePath; }

		void NewScene();
		// Loading Scene means deserialize asset data and present the Scene as "Active"
		// If the file can't be read, it returns false and the active scene stays. If there is none, an empty one without a path is used
		bool LoadScene(const std::string& filePath);
		// Returns false if the file can't be written, the path of the active scene stays then
		bool SaveScene(const std::string& filePath);
		// Compares the active scene with how it was loaded or saved. Only for the Editor, while the scene is not played
		bool HasUnsavedChanges();
		bool SaveScene(Scene* scene, const FilePath& filePath); //TODO: remove once scene registry is used

		// Releases the active scene, for when the application is closed. Listeners are not called
		void CloseScene() { m_ActiveScene.reset(); }

		void LoadStartingScene(); // TODO: also populate SceneRegistry based on AssetRegistry

		void RegisterOnSceneChangeListener(OnSceneChangedListener listener) { m_OnSceneChangeListeners.emplace_back(listener); }
		void RegisterOnScenePreCreateListener(OnScenePreloadListener listener) { m_OnScenePreloadListeners.emplace_back(listener); }
	
	private:
		void NotifyOnSceneChange();
		void NotifyOnScenePreload(std::shared_ptr<Scene> scene);

	private:
		std::shared_ptr<Scene> m_ActiveScene;
		FilePath m_ActiveScenePath;
		std::string m_SavedScene;	// the content when it was loaded or saved, only in the Editor
		std::vector<OnSceneChangedListener> m_OnSceneChangeListeners;
		std::vector<OnScenePreloadListener> m_OnScenePreloadListeners;
	};
}