package fr.blockbeast.model;

/** Une carte. Dans le catalogue, {@code id} vaut 0 : ce n'est l'exemplaire de personne. */
public record Card(
        int id, String modele, String nom, int atk, int def, int pv, int vitesse,
        Rarity rarete, Family famille, String description, boolean dansDeck) {

    /** Le fichier SVG de son dessin ; les cartes forgées ont celui de leur famille. */
    public String artwork() {
        return modele == null || modele.isEmpty() ? "forge-" + famille.key() : modele;
    }
}
