package fr.blockbeast.net;

/** Le serveur a refusé une demande ; le message est fait pour être montré au joueur. */
public final class ServerException extends RuntimeException {
    private final int code;

    public ServerException(int code, String message) {
        super(message);
        this.code = code;
    }

    public int code() {
        return code;
    }
}
