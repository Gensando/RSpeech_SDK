using UnityEngine;

namespace SpeechFramework.Unity;

public class UMMColorPicker
{
    public Color CurrentColor { get; private set; }

    private float hue, sat, val;
    private Texture2D svTexture, hueTexture, ringTexture;
    private bool isDraggingSV = false;
    private bool isDraggingHue = false;
    private float lastGeneratedHue = -1f;

    public UMMColorPicker(Color startingColor)
    {
        CurrentColor = startingColor;
        Color.RGBToHSV(startingColor, out hue, out sat, out val);
    }

    /// <summary>
    /// Draws the color picker inline. Returns TRUE if the color was changed this frame.
    /// </summary>
    public bool Draw()
    {
        bool colorChanged = false;
        InitTextures();

        GUILayout.BeginVertical("box", GUILayout.Width(320));
        
        DrawSVBox(300, 200);
        GUILayout.Space(10);
        
        DrawHueSlider(300, 15);
        GUILayout.Space(10);
        
        colorChanged = DrawPreviewAndHex();

        GUILayout.EndVertical();

        return colorChanged;
    }

    private void DrawSVBox(float width, float height)
    {
        if (Mathf.Abs(lastGeneratedHue - hue) > 0.001f)
        {
            GenerateSVTexture();
            lastGeneratedHue = hue;
        }

        Rect rect = GUILayoutUtility.GetRect(width, height, GUILayout.ExpandWidth(false));
        GUI.DrawTexture(rect, svTexture);

        Event e = Event.current;
        if (e.type == EventType.MouseDown && rect.Contains(e.mousePosition))
        {
            isDraggingSV = true;
            e.Use();
        }
        else if (e.type == EventType.MouseUp) isDraggingSV = false;

        if (isDraggingSV && (e.type == EventType.MouseDrag || e.type == EventType.MouseDown))
        {
            sat = Mathf.Clamp01((e.mousePosition.x - rect.x) / rect.width);
            val = Mathf.Clamp01(1f - ((e.mousePosition.y - rect.y) / rect.height));
            e.Use();
        }

        float cursorX = rect.x + (sat * rect.width);
        float cursorY = rect.y + ((1f - val) * rect.height);
        
        GUI.color = val < 0.5f ? Color.white : Color.black;
        GUI.DrawTexture(new Rect(cursorX - 8, cursorY - 8, 16, 16), ringTexture);
        GUI.color = Color.white;
    }

    private void DrawHueSlider(float width, float height)
    {
        Rect rect = GUILayoutUtility.GetRect(width, height, GUILayout.ExpandWidth(false));
        GUI.DrawTexture(rect, hueTexture);

        Event e = Event.current;
        if (e.type == EventType.MouseDown && rect.Contains(e.mousePosition))
        {
            isDraggingHue = true;
            e.Use();
        }
        else if (e.type == EventType.MouseUp) isDraggingHue = false;

        if (isDraggingHue && (e.type == EventType.MouseDrag || e.type == EventType.MouseDown))
        {
            hue = Mathf.Clamp01((e.mousePosition.x - rect.x) / rect.width);
            e.Use();
        }

        float cursorX = rect.x + (hue * rect.width);
        Rect cursorRect = new Rect(cursorX - 3, rect.y - 2, 6, rect.height + 4);
        
        GUI.color = Color.black;
        GUI.DrawTexture(cursorRect, Texture2D.whiteTexture);
        GUI.color = Color.HSVToRGB(hue, 1f, 1f);
        GUI.DrawTexture(new Rect(cursorRect.x + 1, cursorRect.y + 1, 4, cursorRect.height - 2), Texture2D.whiteTexture);
        GUI.color = Color.white;
    }

    private bool DrawPreviewAndHex()
    {
        bool changed = false;
        GUILayout.BeginHorizontal();

        Color newFinalColor = Color.HSVToRGB(hue, sat, val);
        if (CurrentColor != newFinalColor)
        {
            CurrentColor = newFinalColor;
            changed = true;
        }

        Rect previewRect = GUILayoutUtility.GetRect(30, 30, GUILayout.Width(30));
        if (Event.current.type == EventType.Repaint)
        {
            GUI.color = Color.gray;
            GUI.DrawTexture(previewRect, Texture2D.whiteTexture);
            GUI.color = CurrentColor;
            GUI.DrawTexture(new Rect(previewRect.x + 2, previewRect.y + 2, previewRect.width - 4, previewRect.height - 4), Texture2D.whiteTexture);
            GUI.color = Color.white;
        }

        GUILayout.Space(10);
        
        int r = Mathf.RoundToInt(CurrentColor.r * 255f);
        int g = Mathf.RoundToInt(CurrentColor.g * 255f);
        int b = Mathf.RoundToInt(CurrentColor.b * 255f);
        string hex = $"#{r:X2}{g:X2}{b:X2}";

        GUILayout.Label($"<b>{hex}</b>", new GUIStyle(GUI.skin.label) { richText = true, alignment = TextAnchor.MiddleLeft }, GUILayout.Height(30));

        GUILayout.FlexibleSpace();
        GUILayout.EndHorizontal();

        return changed;
    }

    private void InitTextures()
    {
        if (hueTexture == null)
        {
            hueTexture = new Texture2D(128, 1, TextureFormat.RGB24, false);
            for (int i = 0; i < 128; i++) hueTexture.SetPixel(i, 0, Color.HSVToRGB(i / 127f, 1f, 1f));
            hueTexture.Apply();
        }
        if (svTexture == null)
        {
            svTexture = new Texture2D(64, 64, TextureFormat.RGB24, false);
            svTexture.wrapMode = TextureWrapMode.Clamp;
        }
        if (ringTexture == null)
        {
            ringTexture = new Texture2D(16, 16, TextureFormat.RGBA32, false);
            for (int y = 0; y < 16; y++)
            {
                for (int x = 0; x < 16; x++)
                {
                    float dist = Vector2.Distance(new Vector2(x, y), new Vector2(7.5f, 7.5f));
                    if (dist > 5.5f && dist < 7.5f) ringTexture.SetPixel(x, y, Color.white);
                    else ringTexture.SetPixel(x, y, Color.clear);
                }
            }
            ringTexture.Apply();
        }
    }

    private void GenerateSVTexture()
    {
        for (int y = 0; y < 64; y++)
        {
            for (int x = 0; x < 64; x++)
            {
                float s = x / 63f;
                float v = y / 63f;
                svTexture.SetPixel(x, y, Color.HSVToRGB(hue, s, v));
            }
        }
        svTexture.Apply();
    }
}