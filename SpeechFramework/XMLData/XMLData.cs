using System.Collections.Generic;
using System.Xml.Serialization;

namespace SpeechFramework.XMLData;

[XmlRoot("voices")]
public class VoicesData
{
    [XmlElement("voice")]
    public List<Voice> Voices { get; set; } = [];
}

public class Voice
{
    public string ID => $"{Name}_{Nationality}"; 
    
    [XmlAttribute("name")]
    public string Name { get; set; }
    
    [XmlAttribute("nationality")]
    public string Nationality { get; set; }
}

[XmlRoot("dialogue")]
public class AudioFilesData
{
    [XmlElement("voice")]
    public List<AudioFile> AudioFiles { get; set; } = [];
}

public class AudioFile
{
    [XmlAttribute("speed")]
    public float Speed { get; set; }

    [XmlAttribute("volume")]
    public float Volume { get; set; }
    
    [XmlAttribute("pitch")]
    public float Pitch { get; set; }
    
    [XmlText]
    public string Path { get; set; }
}

[XmlRoot("items")]
public class GenericList
{
    [XmlElement("item")]
    public List<string> Items { get; set; } = [];
}