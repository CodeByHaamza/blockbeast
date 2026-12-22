package fr.blockbeast.net;

import com.google.gson.Gson;
import com.google.gson.JsonElement;
import com.google.gson.JsonObject;
import com.google.gson.JsonParseException;
import java.io.BufferedReader;
import java.io.IOException;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.nio.charset.StandardCharsets;
import java.util.Map;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicInteger;

/**
 * La connexion au serveur : une ligne JSON par message. Chaque réponse retrouve sa demande grâce à
 * son numéro ; tout le reste est une notification.
 */
public final class Connection implements AutoCloseable {
    private static final int CONNECT_TIMEOUT_MS = 4000;
    private static final int ANSWER_TIMEOUT_S = 15;

    /** Reçoit les notifications, puis une fois la fin de la connexion, depuis le thread de lecture. */
    public interface Listener {
        void notified(String action, JsonObject content);

        void closed();
    }

    private final Gson gson = new Gson();
    private final Socket socket = new Socket();
    private final OutputStream output;
    private final Map<Integer, CompletableFuture<JsonObject>> pending = new ConcurrentHashMap<>();
    private final AtomicInteger lastId = new AtomicInteger();
    private final Listener listener;

    public Connection(String host, int port, Listener listener) throws IOException {
        this.listener = listener;
        try {
            socket.connect(new InetSocketAddress(host, port), CONNECT_TIMEOUT_MS);
            output = socket.getOutputStream();
        } catch (IOException e) {
            socket.close();
            throw e;
        }
        Thread.ofPlatform().daemon().name("blockbeast-reseau").start(this::readLoop);
    }

    /** Envoie une demande. Le résultat échoue avec une {@link ServerException} si elle est refusée. */
    public <T> CompletableFuture<T> request(String action, Map<String, ?> content, Class<T> type) {
        int id = lastId.incrementAndGet();
        var answer = new CompletableFuture<JsonObject>();
        pending.put(id, answer);
        try {
            send(Map.of("type", "REQUETE", "id", id, "action", action, "contenu", content));
        } catch (IOException e) {
            answer.completeExceptionally(new ServerException(0, "Le serveur ne répond plus."));
        }
        return answer
                .orTimeout(ANSWER_TIMEOUT_S, TimeUnit.SECONDS)
                .whenComplete((ok, error) -> pending.remove(id))
                .thenApply(json -> gson.fromJson(json, type));
    }

    private synchronized void send(Map<String, ?> message) throws IOException {
        output.write((gson.toJson(message) + "\n").getBytes(StandardCharsets.UTF_8));
        output.flush();
    }

    private void readLoop() {
        try (var reader = new BufferedReader(new InputStreamReader(socket.getInputStream(), StandardCharsets.UTF_8))) {
            for (String line = reader.readLine(); line != null; line = reader.readLine()) receive(line);
        } catch (IOException e) {
            // Connexion coupée : traité comme une fermeture normale, juste en dessous.
        }
        pending.values().forEach(p -> p.completeExceptionally(new ServerException(0, "Le serveur ne répond plus.")));
        listener.closed();
    }

    private void receive(String line) {
        JsonObject message;
        try {
            message = gson.fromJson(line, JsonObject.class);
        } catch (JsonParseException e) {
            return; // une ligne illisible ne doit pas couper la partie
        }
        JsonObject content = message.getAsJsonObject("contenu");
        if ("NOTIFICATION".equals(message.get("type").getAsString())) {
            listener.notified(message.get("action").getAsString(), content);
            return;
        }
        JsonElement id = message.get("id");
        var answer = id == null ? null : pending.get(id.getAsInt());
        if (answer == null) return;
        int code = message.get("code").getAsInt();
        if (code == 200) answer.complete(content);
        else answer.completeExceptionally(new ServerException(code, content.get("message").getAsString()));
    }

    @Override
    public void close() {
        try {
            socket.close();
        } catch (IOException e) {
            // Rien à sauver : la connexion est abandonnée de toute façon.
        }
    }
}
