package fr.blockbeast.net;

import com.google.gson.JsonObject;
import fr.blockbeast.model.Block;
import fr.blockbeast.model.Card;
import fr.blockbeast.model.Fight;
import fr.blockbeast.model.ForgeOrder;
import fr.blockbeast.model.Player;
import fr.blockbeast.model.Profile;
import fr.blockbeast.model.Verdict;
import java.util.List;
import java.util.Map;
import java.util.concurrent.CompletableFuture;

/** Les actions du protocole, une méthode par action (voir docs/PROTOCOLE.md). */
public final class Api {
    private record Cards(List<Card> cartes) {}

    private record Players(List<Player> joueurs) {}

    private record Fights(List<Fight> combats) {}

    private record Blocks(List<Block> blocs) {}

    private final Connection connection;

    public Api(Connection connection) {
        this.connection = connection;
    }

    private CompletableFuture<Void> act(String action, Map<String, ?> content) {
        return connection.request(action, content, JsonObject.class).thenAccept(answer -> {});
    }

    private CompletableFuture<List<Card>> cards(String action, Map<String, ?> content) {
        return connection.request(action, content, Cards.class).thenApply(Cards::cartes);
    }

    public CompletableFuture<Profile> register(String username, String password) {
        return connection.request("INSCRIPTION", Map.of("pseudo", username, "motDePasse", password), Profile.class);
    }

    public CompletableFuture<Profile> login(String username, String password) {
        return connection.request("CONNEXION", Map.of("pseudo", username, "motDePasse", password), Profile.class);
    }

    public CompletableFuture<Profile> profile() {
        return connection.request("PROFIL", Map.of(), Profile.class);
    }

    public CompletableFuture<List<Player>> players() {
        return connection.request("JOUEURS", Map.of(), Players.class).thenApply(Players::joueurs);
    }

    public CompletableFuture<List<Card>> catalogue() {
        return cards("CATALOGUE", Map.of());
    }

    public CompletableFuture<List<Card>> collection(String username) {
        return cards("COLLECTION", Map.of("joueur", username));
    }

    public CompletableFuture<Void> setDeck(List<Integer> cardIds) {
        return act("DECK", Map.of("cartes", cardIds));
    }

    public CompletableFuture<List<Card>> openBooster() {
        return cards("BOOSTER", Map.of());
    }

    public CompletableFuture<Void> recycle(List<Integer> cardIds) {
        return act("RECYCLER", Map.of("cartes", cardIds));
    }

    public CompletableFuture<Card> forge(ForgeOrder order) {
        return cards("CREER_CARTE", order.toContent()).thenApply(List::getFirst);
    }

    public CompletableFuture<Void> challenge(String opponent, List<Integer> team) {
        return act("COMBAT", Map.of("adversaire", opponent, "cartes", team));
    }

    public CompletableFuture<Void> proposeTrade(String receiver, int offered, int wanted) {
        return act("ECHANGE", Map.of("receveur", receiver, "carteOfferte", offered, "carteDemandee", wanted));
    }

    public CompletableFuture<Void> acceptTrade(int request) {
        return act("ACCEPTER", Map.of("demande", request));
    }

    public CompletableFuture<Void> acceptBattle(int request, List<Integer> team) {
        return act("ACCEPTER", Map.of("demande", request, "cartes", team));
    }

    public CompletableFuture<Void> refuse(int request) {
        return act("REFUSER", Map.of("demande", request));
    }

    public CompletableFuture<Void> say(String text) {
        return act("MESSAGE", Map.of("texte", text));
    }

    public CompletableFuture<List<Player>> leaderboard() {
        return connection.request("CLASSEMENT", Map.of(), Players.class).thenApply(Players::joueurs);
    }

    public CompletableFuture<List<Fight>> history() {
        return connection.request("HISTORIQUE", Map.of(), Fights.class).thenApply(Fights::combats);
    }

    /** Les blocs du plus récent au plus ancien ; {@code before} à -1 part du dernier. */
    public CompletableFuture<List<Block>> blocks(int before, int limit) {
        return connection.request("BLOCS", Map.of("avant", before, "limite", limit), Blocks.class).thenApply(Blocks::blocs);
    }

    public CompletableFuture<Verdict> verifyChain() {
        return connection.request("VERIFIER", Map.of(), Verdict.class);
    }
}
