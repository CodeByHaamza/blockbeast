package fr.blockbeast;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertInstanceOf;
import static org.junit.jupiter.api.Assertions.assertThrows;

import com.google.gson.JsonObject;
import com.google.gson.JsonParser;
import fr.blockbeast.model.Family;
import fr.blockbeast.model.ForgeOrder;
import fr.blockbeast.model.Rarity;
import fr.blockbeast.net.Api;
import fr.blockbeast.net.Connection;
import fr.blockbeast.net.ServerException;
import java.io.BufferedReader;
import java.io.IOException;
import java.io.InputStreamReader;
import java.net.ServerSocket;
import java.net.Socket;
import java.nio.charset.StandardCharsets;
import java.util.concurrent.BlockingQueue;
import java.util.concurrent.ExecutionException;
import java.util.concurrent.LinkedBlockingQueue;
import java.util.concurrent.TimeUnit;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

/** Le client face à un serveur factice, sur une vraie socket. */
class ConnectionTest {
    private final BlockingQueue<String> events = new LinkedBlockingQueue<>();
    private ServerSocket listener;
    private Socket peer;
    private BufferedReader requests;
    private Connection connection;
    private Api api;

    @BeforeEach
    void connect() throws IOException {
        listener = new ServerSocket(0);
        connection = new Connection("127.0.0.1", listener.getLocalPort(), new Connection.Listener() {
            @Override
            public void notified(String action, JsonObject content) {
                events.add(action + " " + content);
            }

            @Override
            public void closed() {
                events.add("fermée");
            }
        });
        api = new Api(connection);
        peer = listener.accept();
        requests = new BufferedReader(new InputStreamReader(peer.getInputStream(), StandardCharsets.UTF_8));
    }

    @AfterEach
    void disconnect() throws IOException {
        connection.close();
        peer.close();
        listener.close();
    }

    private void send(String text) throws IOException {
        peer.getOutputStream().write(text.getBytes(StandardCharsets.UTF_8));
    }

    private int nextRequestId() throws IOException {
        return JsonParser.parseString(requests.readLine()).getAsJsonObject().get("id").getAsInt();
    }

    @Test
    void answersFindTheirRequestInAnyOrder() throws Exception {
        var profile = api.profile();
        int first = nextRequestId();
        var players = api.players();
        int second = nextRequestId();
        send("{\"type\":\"REPONSE\",\"id\":" + second + ",\"code\":200,\"contenu\":{\"joueurs\":[{\"pseudo\":\"Léa\",\"bot\":true}]}}\n"
                + "{\"type\":\"NOTIFICATION\",\"action\":\"BLOC_MINE\",\"contenu\":{\"bloc\":3}}\n"
                + "{\"type\":\"REPONSE\",\"id\":" + first + ",\"code\":200,\"contenu\":{\"pseudo\":\"zoe\",\"victoires\":2,\"defaites\":1}}\n");
        assertEquals("Léa", players.get(5, TimeUnit.SECONDS).getFirst().pseudo());
        assertEquals(67, profile.get(5, TimeUnit.SECONDS).winRate());
        assertEquals("BLOC_MINE {\"bloc\":3}", events.poll(5, TimeUnit.SECONDS));
    }

    @Test
    void refusalsCarryTheServerMessage() throws Exception {
        var booster = api.openBooster();
        send("{\"type\":\"REPONSE\",\"id\":" + nextRequestId() + ",\"code\":409,\"contenu\":{\"message\":\"Aucun booster\"}}\n");
        var error = assertThrows(ExecutionException.class, () -> booster.get(5, TimeUnit.SECONDS));
        assertEquals("Aucun booster", assertInstanceOf(ServerException.class, error.getCause()).getMessage());
    }

    @Test
    void cardsAreDecoded() throws Exception {
        var forged = api.forge(new ForgeOrder("Loup", 45, 30, 90, 60, Family.SCALES));
        String line = requests.readLine();
        assertEquals("ecailles", JsonParser.parseString(line).getAsJsonObject().getAsJsonObject("contenu").get("famille").getAsString());
        send("{\"type\":\"REPONSE\",\"id\":1,\"code\":200,\"contenu\":{\"cartes\":[{\"id\":9,\"modele\":\"\",\"nom\":\"Loup\",\"atk\":45,"
                + "\"rarete\":\"forgee\",\"famille\":\"ecailles\"}]}}\n");
        var card = forged.get(5, TimeUnit.SECONDS);
        assertEquals(Rarity.FORGED, card.rarete());
        assertEquals("forge-ecailles", card.artwork());
    }

    @Test
    void aLostServerFailsPendingRequests() throws Exception {
        var profile = api.profile();
        nextRequestId();
        send("ceci n'est pas du JSON\n");
        peer.close();
        assertThrows(ExecutionException.class, () -> profile.get(5, TimeUnit.SECONDS));
        assertEquals("fermée", events.poll(5, TimeUnit.SECONDS));
    }

    @Test
    void theForgeBudgetMatchesTheServer() {
        assertEquals(135, new ForgeOrder("Loup", 45, 30, 90, 60, Family.FANGS).cost());
        assertEquals(Family.FANGS, Family.WINGS.beats());
    }
}
