package fr.blockbeast.model;

import java.util.List;

/** Un combat terminé, avec chaque coup porté : de quoi le rejouer à l'écran. */
public record Battle(
        String attaquant, String defenseur, String gagnant, int campGagnant, int manches,
        List<List<Card>> equipes, List<Strike> coups, int bloc) {

    public record Strike(int camp, int attaquant, int cible, int degats, int pvRestants, int avantage, boolean critique) {}

    public String side(int camp) {
        return camp == 0 ? attaquant : defenseur;
    }
}
