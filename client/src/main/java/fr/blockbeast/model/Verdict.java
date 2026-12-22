package fr.blockbeast.model;

/** Le résultat d'un contrôle complet de la chaîne. */
public record Verdict(boolean valide, int blocs, String message, Integer blocFautif) {}
