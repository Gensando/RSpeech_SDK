using UnityEngine;

namespace SpeechFramework.Unity
{
    public static class UMMClickBlocker
    {
        private static GameObject _blockerBox;
        private static Camera _cachedCamera;
        private const int NGUI_Layer = 14;

        public static void Show()
        {
            if (!_blockerBox)
            {
                _blockerBox = new GameObject("UMM_ClickBlocker");
                Object.DontDestroyOnLoad(_blockerBox);

                _blockerBox.layer = NGUI_Layer; // NGUI Layer

                var col = _blockerBox.AddComponent<BoxCollider>();
                col.size = new Vector3(100000f, 100000f, 1f);
            }

            if (!_cachedCamera)
            {
                _cachedCamera = Camera.main;
            }

            if (_cachedCamera)
            {
                _blockerBox.transform.position = _cachedCamera.transform.position + _cachedCamera.transform.forward * (_cachedCamera.nearClipPlane + 0.5f);
                _blockerBox.transform.rotation = _cachedCamera.transform.rotation;
            }

            _blockerBox.SetActive(true);
        }

        public static void Hide()
        {
            if (_blockerBox)
            {
                _blockerBox.SetActive(false);
            }
        }
    }
}