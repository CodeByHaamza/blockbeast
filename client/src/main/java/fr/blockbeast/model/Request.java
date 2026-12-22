package fr.blockbeast.model;

/** Une demande reçue : un combat, ou un échange (dont les cartes sont alors connues). */
public record Request(int demande, String genre, String de, String vers, Trade cartes) {
    public record Trade(Card offerte, Card demandee) {}

    public boolean isBattle() {
        return "COMBAT".equals(genre);
    }
}
