package fr.blockbeast;

import com.google.gson.Gson;
import com.google.gson.JsonObject;
import fr.blockbeast.model.Battle;
import fr.blockbeast.model.Card;
import fr.blockbeast.model.Message;
import fr.blockbeast.model.Player;
import fr.blockbeast.model.Profile;
import fr.blockbeast.model.Request;
import fr.blockbeast.net.Api;
import fr.blockbeast.net.Connection;
import java.util.List;
import java.util.concurrent.CompletableFuture;
import java.util.function.Consumer;
import javafx.application.Platform;
import javafx.beans.property.ObjectProperty;
import javafx.beans.property.ReadOnlyIntegerProperty;
import javafx.beans.property.ReadOnlyIntegerWrapper;
import javafx.beans.property.SimpleObjectProperty;
import javafx.collections.FXCollections;
import javafx.collections.ObservableList;

/**
 * Ce que le client sait de la partie. Les vues observent ces propriétés et n'écoutent jamais le
 * réseau. Tout se lit et s'écrit sur le thread de JavaFX.
 */
public final class Game implements Connection.Listener {
    private static final int MESSAGES_KEPT = 100;

    private final Gson gson = new Gson();
    private final ObjectProperty<Profile> profile = new SimpleObjectProperty<>();
    private final ObservableList<Card> cards = FXCollections.observableArrayList();
    private final ObservableList<Player> players = FXCollections.observableArrayList();
    private final ObservableList<Message> messages = FXCollections.observableArrayList();
    private final ObservableList<Request> requests = FXCollections.observableArrayList();
    private final ReadOnlyIntegerWrapper lastBlock = new ReadOnlyIntegerWrapper(-1);

    private Api api;
    private Runnable onDisconnected = () -> {};
    private Consumer<Battle> onBattle = battle -> {};
    private Consumer<String> onNews = text -> {};

    /** À appeler une fois identifié, sur le thread de JavaFX. */
    public void start(Api api, Profile me) {
        this.api = api;
        profile.set(me);
        refreshCards();
        refreshPlayers();
    }

    public void onDisconnected(Runnable action) {
        onDisconnected = action;
    }

    public void onBattle(Consumer<Battle> action) {
        onBattle = action;
    }

    /** Les petites nouvelles à afficher quelques secondes. */
    public void onNews(Consumer<String> action) {
        onNews = action;
    }

    public ObjectProperty<Profile> profile() {
        return profile;
    }

    public String me() {
        return profile.get().pseudo();
    }

    public ObservableList<Card> cards() {
        return cards;
    }

    public List<Card> deck() {
        return cards.stream().filter(Card::dansDeck).toList();
    }

    public ObservableList<Player> players() {
        return players;
    }

    public ObservableList<Message> messages() {
        return messages;
    }

    public ObservableList<Request> requests() {
        return requests;
    }

    public ReadOnlyIntegerProperty lastBlock() {
        return lastBlock.getReadOnlyProperty();
    }

    public CompletableFuture<Void> refreshCards() {
        return api.collection(me()).thenAcceptAsync(cards::setAll, Platform::runLater);
    }

    public CompletableFuture<Void> refreshProfile() {
        return api.profile().thenAcceptAsync(profile::set, Platform::runLater);
    }

    private void refreshPlayers() {
        api.players().thenAcceptAsync(
                online -> players.setAll(online.stream().filter(p -> !p.pseudo().equals(me())).toList()), Platform::runLater);
    }

    @Override
    public void closed() {
        Platform.runLater(() -> onDisconnected.run());
    }

    @Override
    public void notified(String action, JsonObject content) {
        Platform.runLater(() -> {
            if (api != null) handle(action, content);
        });
    }

    private void handle(String action, JsonObject content) {
        switch (action) {
            case "JOUEUR_CONNECTE", "JOUEUR_DECONNECTE" -> refreshPlayers();
            case "MESSAGE" -> {
                messages.add(gson.fromJson(content, Message.class));
                if (messages.size() > MESSAGES_KEPT) messages.removeFirst();
            }
            case "BLOC_MINE" -> lastBlock.set(content.get("bloc").getAsInt());
            case "TIRAGE_RARE" -> {
                // Pas la sienne : l'annonce gâcherait l'ouverture du booster.
                String player = text(content, "pseudo");
                if (!player.equals(me())) onNews.accept(player + " a tiré " + text(content, "carte") + " !");
            }
            case "COMBAT_PROPOSE", "ECHANGE_PROPOSE" -> requests.add(gson.fromJson(content, Request.class));
            case "DEMANDE_REFUSEE" -> drop(content, "%s a refusé.");
            case "DEMANDE_ANNULEE" -> drop(content, "La demande entre toi et %s est annulée.");
            case "DEMANDE_EXPIREE" -> drop(content, "La demande entre toi et %s a expiré.");
            case "COMBAT_RESULTAT" -> {
                refreshProfile();
                onBattle.accept(gson.fromJson(content, Battle.class));
            }
            case "ECHANGE_CONCLU" -> {
                refreshCards();
                refreshProfile();
                onNews.accept("Échange conclu avec " + other(content) + " !");
            }
            default -> { /* un serveur plus récent peut en envoyer d'autres */ }
        }
    }

    private void drop(JsonObject content, String news) {
        int id = content.get("demande").getAsInt();
        requests.removeIf(r -> r.demande() == id);
        onNews.accept(news.formatted(other(content)));
    }

    private String other(JsonObject content) {
        String from = text(content, "de");
        return from.equals(me()) ? text(content, "vers") : from;
    }

    private static String text(JsonObject content, String key) {
        return content.get(key).getAsString();
    }
}
