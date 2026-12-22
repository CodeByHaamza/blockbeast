package fr.blockbeast.ui;

import fr.blockbeast.model.Card;
import java.util.List;
import javafx.collections.ListChangeListener;
import javafx.collections.WeakListChangeListener;
import javafx.geometry.Pos;
import javafx.scene.Node;
import javafx.scene.control.Button;
import javafx.scene.control.ComboBox;
import javafx.scene.layout.HBox;
import javafx.scene.layout.Priority;
import javafx.scene.layout.StackPane;
import javafx.scene.layout.VBox;

/** Le marché : une carte contre une carte, avec un joueur connecté. */
final class MarketPage extends VBox {
    private final Desk desk;
    private final ComboBox<String> partner = new ComboBox<>();
    private final CardGrid mine = new CardGrid(112);
    private final CardGrid theirs = new CardGrid(112);
    private final StackPane offered = slot("Ta carte");
    private final StackPane wanted = slot("Sa carte");
    private final Button propose;
    private final ListChangeListener<Object> playersChanged = change -> showPartners();
    private final ListChangeListener<Object> cardsChanged = change -> showCards();
    private List<Card> partnerCards = List.of();
    private Card give;
    private Card take;

    MarketPage(Desk desk) {
        super(14);
        this.desk = desk;
        propose = Ui.button("Proposer l'échange", this::propose, "primary");
        partner.setPromptText("Avec qui ?");
        partner.valueProperty().addListener((o, before, now) -> loadPartner(now));

        var table = new HBox(24, offered, Icon.SWAP.draw(40, Theme.GOLD), wanted, propose);
        table.setAlignment(Pos.CENTER);
        var tableau = Ui.panel(null, table);
        var grids = new HBox(18, column("Tes cartes", mine), column("Ses cartes", theirs));
        VBox.setVgrow(grids, Priority.ALWAYS);
        getChildren().addAll(Ui.row(14, Ui.label("Marché aux créatures", "titre"), Ui.spacer(), partner), tableau, grids);

        desk.game().players().addListener(new WeakListChangeListener<>(playersChanged));
        desk.game().cards().addListener(new WeakListChangeListener<>(cardsChanged));
        showPartners();
        showCards();
    }

    private static Node column(String title, CardGrid grid) {
        var panel = Ui.panel(title, Ui.scroll(grid));
        panel.setPrefWidth(400);
        return Ui.grow(panel);
    }

    private static StackPane slot(String text) {
        var slot = new StackPane(Ui.label(text, "muted"));
        slot.getStyleClass().add("emplacement");
        slot.setMinSize(130, 173);
        slot.setMaxSize(130, 173);
        return slot;
    }

    private static void fill(StackPane slot, Card card, String empty) {
        slot.getChildren().setAll(card == null ? Ui.label(empty, "muted") : new CardView(card, 130));
    }

    private void showPartners() {
        var names = desk.game().players().stream().map(p -> p.pseudo()).toList();
        String before = partner.getValue();
        partner.getItems().setAll(names);
        partner.setValue(names.contains(before) ? before : names.isEmpty() ? null : names.getFirst());
    }

    private void loadPartner(String username) {
        partnerCards = List.of();
        take = null;
        showCards();
        if (username == null) return;
        Ui.when(desk.api().collection(username), cards -> {
            if (!username.equals(partner.getValue())) return; // le joueur a changé d'avis entre-temps
            partnerCards = cards;
            showCards();
        }, desk::error);
    }

    private void showCards() {
        var cards = desk.game().cards();
        if (give != null && cards.stream().noneMatch(c -> c.id() == give.id())) {
            // L'échange vient d'être conclu : les deux côtés ont changé.
            give = null;
            loadPartner(partner.getValue());
            return;
        }
        mine.show(cards, card -> give != null && card.id() == give.id(), card -> {
            give = card;
            showCards();
        });
        theirs.show(partnerCards, card -> take != null && card.id() == take.id(), card -> {
            take = card;
            showCards();
        });
        fill(offered, give, "Ta carte");
        fill(wanted, take, "Sa carte");
        propose.setDisable(give == null || take == null);
    }

    private void propose() {
        String receiver = partner.getValue();
        Ui.when(desk.api().proposeTrade(receiver, give.id(), take.id()), sent -> desk.toast("Proposition envoyée à " + receiver + "."), desk::error);
    }
}
