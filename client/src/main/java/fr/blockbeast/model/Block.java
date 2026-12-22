package fr.blockbeast.model;

import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.HexFormat;

/** Un bloc de la chaîne. Le client en recalcule l'empreinte lui-même, sans croire le serveur. */
public record Block(
        int id, long horodatage, String precedent, long nonce, String hash, int idAuteur, String auteur, String contenu) {
    public static final String GENESIS_LINK = "0".repeat(64);
    public static final String DIFFICULTY = "000";

    public String computeHash() {
        String text = id + "|" + horodatage + "|" + precedent + "|" + idAuteur + "|" + contenu + "|" + nonce;
        try {
            byte[] digest = MessageDigest.getInstance("SHA-256").digest(text.getBytes(StandardCharsets.UTF_8));
            return HexFormat.of().formatHex(digest);
        } catch (NoSuchAlgorithmException e) {
            throw new IllegalStateException("toute machine Java fournit SHA-256", e);
        }
    }

    /** Vrai si l'empreinte correspond au contenu et porte la preuve de travail. */
    public boolean isIntact() {
        return hash.startsWith(DIFFICULTY) && hash.equals(computeHash());
    }

    /** Vrai si ce bloc suit bien {@code previous} ({@code null} pour la genèse). */
    public boolean follows(Block previous) {
        return previous == null
                ? id == 0 && precedent.equals(GENESIS_LINK)
                : id == previous.id + 1 && precedent.equals(previous.computeHash());
    }

    public Block withContent(String content) {
        return new Block(id, horodatage, precedent, nonce, hash, idAuteur, auteur, content);
    }

    /** Refait la preuve de travail : cherche le nonce qui donne une empreinte en « 000 ». */
    public Block mineAgain(String previousHash) {
        for (long attempt = 0; ; attempt++) {
            var candidate = new Block(id, horodatage, previousHash, attempt, "", idAuteur, auteur, contenu);
            String found = candidate.computeHash();
            if (found.startsWith(DIFFICULTY)) return new Block(id, horodatage, previousHash, attempt, found, idAuteur, auteur, contenu);
        }
    }
}
