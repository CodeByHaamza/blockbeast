package fr.blockbeast.model;

import com.google.gson.annotations.SerializedName;

/** Les familles, dans l'ordre du cycle : chacune domine la suivante. */
public enum Family {
    @SerializedName("crocs") FANGS("crocs", "Crocs", "#f0663f"),
    @SerializedName("cornes") HORNS("cornes", "Cornes", "#58b368"),
    @SerializedName("ecailles") SCALES("ecailles", "Écailles", "#35a7c9"),
    @SerializedName("ailes") WINGS("ailes", "Ailes", "#8f7bea");

    private final String key;
    private final String label;
    private final String color;

    Family(String key, String label, String color) {
        this.key = key;
        this.label = label;
        this.color = color;
    }

    /** Le nom utilisé par le protocole et par les fichiers de dessin. */
    public String key() {
        return key;
    }

    public String label() {
        return label;
    }

    public String color() {
        return color;
    }

    public Family beats() {
        return values()[(ordinal() + 1) % values().length];
    }
}
