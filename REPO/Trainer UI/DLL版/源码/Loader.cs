using System.Threading.Tasks;
using UnifromCheat_REPO.Utils;
using UnityEngine;

namespace UnifromCheat_REPO
{
    public class Loader
    {
        public static GameObject LoaderObject;

        public static void Load()
        {
            FireboxConsole.FireLog("[Unifrom] Loader.Load entered.");
            AssemblyLoader.Init();
            FireboxConsole.Init();
            
            if (GameObject.Find("UnifromLoader") != null)
            {
                FireboxConsole.FireLog("Unifrom can only be one :)");
                return;
            }
            
            LoaderObject = new GameObject("UnifromLoader");
            FireboxConsole.FireLog("[Unifrom] Loader object created.");
            LoaderObject.AddComponent<Core>();
            FireboxConsole.FireLog("[Unifrom] Core component attached.");

            Object.DontDestroyOnLoad(LoaderObject);
            FireboxConsole.FireLog("[Unifrom] Loader object marked DontDestroyOnLoad.");
        }
    }
}
