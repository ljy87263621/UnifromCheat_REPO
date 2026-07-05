using UnityEngine;

namespace UnifromCheat_REPO
{
    public class UnifromGuiHost : MonoBehaviour
    {
        private void OnGUI()
        {
            Core.Instance?.DrawUnifromGui();
        }
    }
}
