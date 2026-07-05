using UnityEngine;
using UnityEngine.InputSystem;

namespace UnifromCheat_REPO
{
    public class UnifromGuiHost : MonoBehaviour
    {
        private void Update()
        {
            if (WasMenuHotkeyPressed())
                Core.Instance?.ToggleMenu("GuiHost.Update");
        }

        private void OnGUI()
        {
            Core.Instance?.DrawUnifromGui();
        }

        private static bool WasMenuHotkeyPressed()
        {
            var keyboard = Keyboard.current;
            if (keyboard != null && (keyboard.insertKey.wasPressedThisFrame || keyboard.rightAltKey.wasPressedThisFrame
                || keyboard.f11Key.wasPressedThisFrame))
                return true;

            return Input.GetKeyDown(KeyCode.Insert) || Input.GetKeyDown(KeyCode.RightAlt) || Input.GetKeyDown(KeyCode.F11);
        }
    }
}
