package fr.blockbeast.model;

/** Une ligne de l'historique des combats. */
public record Fight(int bloc, long horodatage, String adversaire, boolean victoire, int manches) {}
