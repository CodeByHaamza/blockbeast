package fr.blockbeast.model;

public record Profile(
        int id, String pseudo, int victoires, int defaites, int boosters, int prochainBooster, int cartes, int modeles) {

    public int winRate() {
        int total = victoires + defaites;
        return total == 0 ? 0 : Math.round(100f * victoires / total);
    }
}
