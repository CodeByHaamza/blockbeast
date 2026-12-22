package fr.blockbeast.model;

import java.util.Map;

/** Une carte à forger. Le coût et les bornes suivent les règles du serveur, qui reste seul juge. */
public record ForgeOrder(String name, int atk, int def, int hp, int speed, Family family) {
    public static final int BUDGET = 140;
    public static final int NAME_MAX = 24;
    public static final Range ATK = new Range(5, 70);
    public static final Range DEF = new Range(5, 50);
    public static final Range HP = new Range(30, 150);
    public static final Range SPEED = new Range(1, 100);

    public record Range(int min, int max) {}

    public int cost() {
        return atk + def + hp / 2 + speed / 4;
    }

    public boolean affordable() {
        return cost() <= BUDGET;
    }

    /** L'aperçu de la carte, avant de la forger. */
    public Card preview() {
        return new Card(0, "", name.isBlank() ? "Sans nom" : name, atk, def, hp, speed, Rarity.FORGED, family, "Forgée par un joueur.", false);
    }

    public Map<String, Object> toContent() {
        return Map.of("nom", name, "atk", atk, "def", def, "pv", hp, "vitesse", speed, "famille", family.key());
    }
}
