package fr.blockbeast.model;

import com.google.gson.annotations.SerializedName;

public enum Rarity {
    @SerializedName("commun") COMMON("Commun", "#9aa3b5"),
    @SerializedName("peu_commun") UNCOMMON("Peu commun", "#4fc07a"),
    @SerializedName("rare") RARE("Rare", "#3d9df2"),
    @SerializedName("epique") EPIC("Épique", "#a865f0"),
    @SerializedName("legendaire") LEGENDARY("Légendaire", "#ffa62b"),
    @SerializedName("mythique") MYTHIC("Mythique", "#ff4f7b"),
    @SerializedName("forgee") FORGED("Forgée", "#d8c3a5");

    private final String label;
    private final String color;

    Rarity(String label, String color) {
        this.label = label;
        this.color = color;
    }

    public String label() {
        return label;
    }

    public String color() {
        return color;
    }

    /** Les cartes qui brillent. */
    public boolean shines() {
        return this == EPIC || this == LEGENDARY || this == MYTHIC;
    }
}
