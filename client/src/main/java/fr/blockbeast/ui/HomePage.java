package fr.blockbeast.ui;

import fr.blockbeast.model.Message;
import fr.blockbeast.model.Player;
import fr.blockbeast.model.Profile;
import javafx.animation.Animation;
import javafx.animation.KeyFrame;
import javafx.animation.Timeline;
import javafx.beans.value.ChangeListener;
import javafx.beans.value.WeakChangeListener;
import javafx.collections.ListChangeListener;
import javafx.collections.WeakListChangeListener;
import javafx.scene.Node;
import javafx.scene.control.Label;
import javafx.scene.control.ScrollPane;
import javafx.scene.control.TextField;
import javafx.scene.layout.HBox;
import javafx.scene.layout.VBox;
import javafx.scene.text.Text;
import javafx.scene.text.TextFlow;
import javafx.util.Duration;

/** L'accueil : le profil, le deck, qui est là, et la discussion. */
final class HomePage extends HBox {
    /** Cinq cartes de front dans la plus petite fenêtre permise. */
    private static final double DECK_CARD_WIDTH = 126;

    private final Desk desk;
    private final Label boosters = new Label();
    private final Label wins = new Label();
    private final Label rate = new Label();
    private final Label album = new Label();
    private final Label countdown = Ui.label("", "muted");
    private final CardGrid deck = new CardGrid(DECK_CARD_WIDTH);
    private final VBox players = new VBox(8);
    private final VBox chat = new VBox(6);
    private final ScrollPane chatScroll = Ui.scroll(chat);
    private int secondsLeft;

    // Gardés en champs : les pages sont recréées, leurs écouteurs faibles vivent autant qu'elles.
    private final ChangeListener<Profile> profileChanged = (o, before, now) -> showProfile(now);
    private final ListChangeListener<Object> cardsChanged = change -> showDeck();
    private final ListChangeListener<Object> playersChanged = change -> showPlayers();
    private final ListChangeListener<Object> messagesChanged = change -> showMessages();

    HomePage(Desk desk) {
        super(18);
        this.desk = desk;
        var game = desk.game();
        var tiles = new HBox(12, Ui.stat(boosters, "boosters à ouvrir"), Ui.stat(wins, "victoires"),
                Ui.stat(rate, "de réussite"), Ui.stat(album, "créatures sur 52"));
        var left = new VBox(18, Ui.label("Bienvenue, " + game.me(), "titre"), countdown, tiles, Ui.panel("Ton deck", deck));
        Ui.grow(left);

        var input = new TextField();
        input.setPromptText("Écris à tout le monde, puis Entrée");
        input.setOnAction(event -> {
            if (input.getText().isBlank()) return;
            Ui.when(desk.api().say(input.getText().strip()), sent -> input.clear(), desk::error);
        });
        var talk = Ui.panel("Discussion", chatScroll, input);
        VBox.setVgrow(talk, javafx.scene.layout.Priority.ALWAYS);
        var right = new VBox(18, Ui.panel("En ligne", players), talk);
        right.setMinWidth(320);
        right.setMaxWidth(320);
        getChildren().addAll(left, right);

        game.profile().addListener(new WeakChangeListener<>(profileChanged));
        game.cards().addListener(new WeakListChangeListener<>(cardsChanged));
        game.players().addListener(new WeakListChangeListener<>(playersChanged));
        game.messages().addListener(new WeakListChangeListener<>(messagesChanged));
        showProfile(game.profile().get());
        showDeck();
        showPlayers();
        showMessages();
        startCountdown();
    }

    private void startCountdown() {
        var clock = new Timeline(new KeyFrame(Duration.seconds(1), event -> tick()));
        clock.setCycleCount(Animation.INDEFINITE);
        sceneProperty().addListener((o, before, scene) -> {
            if (scene == null) clock.stop();
            else clock.play();
        });
        desk.game().refreshProfile();
    }

    private void tick() {
        if (secondsLeft > 0 && --secondsLeft == 0) desk.game().refreshProfile();
        countdown.setText(desk.game().profile().get().boosters() >= 10
                ? "Ta réserve est pleine : ouvre tes boosters à l'Atelier."
                : "Prochain booster offert dans %d min %02d s, ou en gagnant un combat.".formatted(secondsLeft / 60, secondsLeft % 60));
    }

    private void showProfile(Profile profile) {
        boosters.setText(String.valueOf(profile.boosters()));
        wins.setText(String.valueOf(profile.victoires()));
        rate.setText(profile.winRate() + " %");
        album.setText(String.valueOf(profile.modeles()));
        secondsLeft = profile.prochainBooster() + 1;
        tick();
    }

    private void showDeck() {
        deck.getChildren().setAll(desk.game().deck().stream().map(card -> new CardView(card, DECK_CARD_WIDTH)).toList());
    }

    private void showPlayers() {
        players.getChildren().setAll(desk.game().players().stream().map(HomePage::playerRow).toList());
        if (players.getChildren().isEmpty()) players.getChildren().add(Ui.paragraph("Personne d'autre pour l'instant.", "muted"));
    }

    private static Node playerRow(Player player) {
        return Ui.row(8, Ui.playerName(player.pseudo(), player.bot()), Ui.spacer(), Ui.label("En ligne", "pastille", "vert"));
    }

    private void showMessages() {
        chat.getChildren().setAll(desk.game().messages().stream().map(HomePage::line).toList());
        if (chat.getChildren().isEmpty()) chat.getChildren().add(Ui.paragraph("Dis bonjour !", "muted"));
        chatScroll.applyCss();
        chatScroll.layout();
        chatScroll.setVvalue(1);
    }

    private static Node line(Message message) {
        var author = new Text(message.de() + (message.prive() ? " (en privé) " : " "));
        author.getStyleClass().add("auteur");
        var text = new Text(message.texte());
        text.getStyleClass().add("texte");
        return new TextFlow(author, text);
    }
}
