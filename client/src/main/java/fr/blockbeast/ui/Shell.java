package fr.blockbeast.ui;

import fr.blockbeast.Game;
import fr.blockbeast.model.Battle;
import fr.blockbeast.model.Request;
import fr.blockbeast.net.Api;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Deque;
import java.util.List;
import java.util.function.Supplier;
import javafx.animation.FadeTransition;
import javafx.animation.PauseTransition;
import javafx.animation.SequentialTransition;
import javafx.animation.TranslateTransition;
import javafx.collections.ListChangeListener;
import javafx.geometry.Insets;
import javafx.geometry.Pos;
import javafx.scene.Node;
import javafx.scene.control.Label;
import javafx.scene.control.ToggleButton;
import javafx.scene.control.ToggleGroup;
import javafx.scene.input.KeyCode;
import javafx.scene.input.KeyEvent;
import javafx.scene.layout.BorderPane;
import javafx.scene.layout.HBox;
import javafx.scene.layout.StackPane;
import javafx.scene.layout.VBox;
import javafx.util.Duration;

/** La fenêtre principale : en-tête, page, navigation, et par-dessus les demandes et les messages. */
public final class Shell extends StackPane implements Desk {
    private final Api api;
    private final Game game;
    private final BorderPane frame = new BorderPane();
    private final HBox navigation = new HBox();
    private final List<ToggleButton> tabs = new ArrayList<>();
    private final ToggleGroup group = new ToggleGroup();
    private final VBox requests = new VBox(12);
    private final VBox toasts = new VBox(8);
    private final Deque<Battle> waitingBattles = new ArrayDeque<>();
    private Node overlay;

    public Shell(Api api, Game game) {
        this.api = api;
        this.game = game;
        getStyleClass().add("fenetre");

        navigation.getStyleClass().add("navigation");
        addTab("Accueil", Icon.HOME, () -> new HomePage(this));
        addTab("Collection", Icon.CARDS, () -> new CollectionPage(this));
        addTab("Atelier", Icon.HAMMER, () -> new WorkshopPage(this));
        addTab("Arène", Icon.SWORD, () -> new ArenaPage(this));
        addTab("Marché", Icon.SWAP, () -> new MarketPage(this));
        addTab("Chaîne", Icon.CHAIN, () -> new ChainPage(this));

        frame.setTop(header());
        frame.setBottom(navigation);
        requests.setAlignment(Pos.TOP_RIGHT);
        requests.setPickOnBounds(false);
        requests.setPadding(new Insets(80, 20, 0, 0));
        toasts.setAlignment(Pos.BOTTOM_CENTER);
        toasts.setMouseTransparent(true);
        toasts.setPadding(new Insets(0, 0, 96, 0));
        getChildren().addAll(frame, requests, toasts);

        game.requests().addListener((ListChangeListener<Request>) change -> showRequests());
        game.onBattle(this::showBattle);
        game.onNews(news -> {
            if (overlay == null) toast(news); // rien ne doit couvrir une ouverture ou un combat
        });
        addEventFilter(KeyEvent.KEY_PRESSED, this::shortcut);
        tabs.getFirst().fire();
    }

    private Node header() {
        var name = Ui.label("", "strong");
        var boosters = Ui.label("", "strong");
        var record = Ui.label("", "strong");
        game.profile().addListener((o, before, now) -> fill(name, boosters, record));
        fill(name, boosters, record);

        var mute = new ToggleButton();
        mute.getStyleClass().add("icone");
        mute.selectedProperty().bindBidirectional(Sound.muted());
        Runnable draw = () -> mute.setGraphic((mute.isSelected() ? Icon.MUTE : Icon.SOUND).draw(20, null));
        mute.selectedProperty().addListener((o, before, now) -> draw.run());
        mute.setAccessibleText("Couper ou remettre le son");
        draw.run();

        var header = Ui.row(22, Ui.label("BlockBeast", "logo-petit"), Ui.spacer(),
                Ui.row(8, Icon.PACK.draw(20, "#ff7a4d"), boosters),
                Ui.row(8, Icon.TROPHY.draw(20, Theme.GOLD), record),
                Ui.row(8, Icon.PERSON.draw(20, "#a79cc9"), name), mute);
        header.getStyleClass().add("entete");
        return header;
    }

    private void fill(Label name, Label boosters, Label record) {
        var profile = game.profile().get();
        name.setText(profile.pseudo());
        boosters.setText(profile.boosters() + (profile.boosters() > 1 ? " boosters" : " booster"));
        record.setText(profile.victoires() + " V / " + profile.defaites() + " D");
    }

    private void addTab(String title, Icon icon, Supplier<Node> page) {
        var tab = new ToggleButton(title, icon.draw(24, null));
        tab.setToggleGroup(group);
        tab.getStyleClass().add("onglet");
        tab.setId("onglet-" + (tabs.size() + 1));
        tab.setOnAction(event -> {
            tab.setSelected(true); // un onglet déjà ouvert ne se referme pas
            Sound.CLICK.play();
            show(page.get());
        });
        Ui.grow(tab);
        tabs.add(tab);
        navigation.getChildren().add(tab);
    }

    private void show(Node page) {
        frame.setCenter(page);
        BorderPane.setMargin(page, new Insets(18, 22, 18, 22));
        var appearing = new FadeTransition(Duration.millis(180), page);
        appearing.setFromValue(0);
        appearing.setToValue(1);
        var sliding = new TranslateTransition(Duration.millis(180), page);
        sliding.setFromY(14);
        sliding.setToY(0);
        appearing.play();
        sliding.play();
    }

    /** F1 à F6 : les pages. */
    private void shortcut(KeyEvent event) {
        int index = event.getCode().ordinal() - KeyCode.F1.ordinal();
        if (index >= 0 && index < tabs.size() && overlay == null) {
            tabs.get(index).fire();
            event.consume();
        }
    }

    // -------------------------------------------------------------- demandes

    private void showRequests() {
        requests.getChildren().setAll(game.requests().stream().map(this::requestPanel).toList());
        if (!requests.getChildren().isEmpty()) Sound.NOTIFY.play();
    }

    private Node requestPanel(Request request) {
        Runnable refuse = () -> {
            game.requests().remove(request);
            Ui.when(api.refuse(request.demande()), done -> {}, this::error);
        };
        var panel = Ui.panel(request.isBattle() ? request.de() + " te défie !" : request.de() + " propose un échange");
        if (request.isBattle()) {
            panel.getChildren().add(Ui.row(10,
                    Ui.button("Choisir mon équipe", () -> pickTeam(request), "primary"), Ui.button("Refuser", refuse)));
        } else {
            var trade = request.cartes();
            panel.getChildren().addAll(
                    Ui.row(12, column("Tu reçois", trade.offerte()), Icon.SWAP.draw(26, Theme.GOLD), column("Tu donnes", trade.demandee())),
                    Ui.row(10, Ui.button("Accepter", () -> answer(request, api.acceptTrade(request.demande())), "primary"), Ui.button("Refuser", refuse)));
        }
        panel.getStyleClass().add("demande");
        panel.setMaxSize(USE_PREF_SIZE, USE_PREF_SIZE);
        return panel;
    }

    private static Node column(String title, fr.blockbeast.model.Card card) {
        var column = new VBox(6, Ui.label(title, "muted"), new CardView(card, 120));
        column.setAlignment(Pos.CENTER);
        return column;
    }

    private void pickTeam(Request request) {
        var picker = Ui.panel("Combat contre " + request.de(), new TeamPicker(game.cards(), 150, "Combattre", team -> {
            closeOverlay();
            answer(request, api.acceptBattle(request.demande(), team));
        }), Ui.button("Plus tard", this::closeOverlay));
        picker.setMaxSize(860, USE_PREF_SIZE);
        open(new StackPane(picker));
    }

    private void answer(Request request, java.util.concurrent.CompletableFuture<Void> sent) {
        game.requests().remove(request);
        Ui.when(sent, done -> {}, this::error);
    }

    // --------------------------------------------------------------- combats

    /** Un combat qui arrive pendant une autre animation attend son tour. */
    private void showBattle(Battle battle) {
        if (overlay != null) waitingBattles.add(battle);
        else open(new BattleReplay(battle, game.me(), this::closeOverlay));
    }

    // ------------------------------------------------------------------ Desk

    @Override
    public Api api() {
        return api;
    }

    @Override
    public Game game() {
        return game;
    }

    @Override
    public void open(Node scene) {
        if (overlay != null) getChildren().remove(overlay);
        overlay = scene;
        toasts.getChildren().clear();
        scene.getStyleClass().add("superposition");
        getChildren().add(getChildren().indexOf(toasts), scene);
        frame.setDisable(true);
        requests.setVisible(false);
        scene.requestFocus();
    }

    @Override
    public void closeOverlay() {
        getChildren().remove(overlay);
        overlay = null;
        frame.setDisable(false);
        requests.setVisible(true);
        if (!waitingBattles.isEmpty()) showBattle(waitingBattles.poll());
    }

    @Override
    public void toast(String text) {
        show(text, "toast");
    }

    @Override
    public void error(String text) {
        Sound.ERROR.play();
        show(text, "toast-erreur");
    }

    private void show(String text, String style) {
        var toast = Ui.label(text, style);
        toasts.getChildren().add(toast);
        var fading = new FadeTransition(Duration.millis(400), toast);
        fading.setToValue(0);
        var life = new SequentialTransition(new PauseTransition(Duration.seconds(3.2)), fading);
        life.setOnFinished(event -> toasts.getChildren().remove(toast));
        life.play();
    }
}
