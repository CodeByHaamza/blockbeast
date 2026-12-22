package fr.blockbeast.ui;

import fr.blockbeast.model.Card;
import fr.blockbeast.model.Family;
import fr.blockbeast.model.Rarity;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.HashSet;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Set;
import java.util.function.Function;
import java.util.stream.Collectors;
import java.util.stream.Stream;
import javafx.collections.ListChangeListener;
import javafx.collections.WeakListChangeListener;
import javafx.scene.control.Button;
import javafx.scene.control.ComboBox;
import javafx.scene.control.Label;
import javafx.scene.control.TextField;
import javafx.scene.control.ToggleButton;
import javafx.scene.control.ToggleGroup;
import javafx.scene.layout.VBox;
import javafx.util.StringConverter;

/** Toutes les cartes du joueur, son deck, et l'album des 52 créatures. */
final class CollectionPage extends VBox {
    private static final int DECK_SIZE = 5;
    private static final int RECYCLE_SIZE = 5;

    private final Desk desk;
    private final Label summary = Ui.label("", "muted");
    private final CardGrid grid = new CardGrid(158);
    private final ToggleButton mine = new ToggleButton("Mes cartes");
    private final ToggleButton album = new ToggleButton("Album");
    private final ToggleButton recycling = new ToggleButton("Recycler");
    private final Button duplicates = Ui.button("Prendre des doublons", this::pickDuplicates);
    private final Button recycle = Ui.button("Rendre 5 cartes contre 1 booster", this::recycle, "primary");
    private final Set<Integer> returned = new LinkedHashSet<>();
    private final ComboBox<Rarity> rarity = filter(Rarity.values(), "Toutes les raretés", Rarity::label);
    private final ComboBox<Family> family = filter(Family.values(), "Toutes les familles", Family::label);
    private final TextField search = new TextField();
    private final ListChangeListener<Object> cardsChanged = change -> refresh();
    private List<Card> catalogue = List.of();

    CollectionPage(Desk desk) {
        super(14);
        this.desk = desk;
        var group = new ToggleGroup();
        mine.setToggleGroup(group);
        album.setToggleGroup(group);
        recycling.setToggleGroup(group);
        mine.setSelected(true);
        group.selectedToggleProperty().addListener((o, before, now) -> {
            returned.clear();
            if (now == null) before.setSelected(true);
            else refresh();
        });
        search.setPromptText("Chercher une créature");
        search.textProperty().addListener((o, before, now) -> refresh());
        getChildren().addAll(
                Ui.row(12, Ui.label("Collection", "titre"), Ui.spacer(), duplicates, recycle, mine, album, recycling),
                Ui.row(12, rarity, family, search, Ui.spacer(), summary), Ui.scroll(grid));
        desk.game().cards().addListener(new WeakListChangeListener<>(cardsChanged));
        Ui.when(desk.api().catalogue(), cards -> {
            catalogue = cards;
            refresh();
        }, desk::error);
        refresh();
    }

    private <T> ComboBox<T> filter(T[] values, String all, Function<T, String> label) {
        var box = new ComboBox<T>();
        box.getItems().add(null);
        box.getItems().addAll(values);
        box.setConverter(new StringConverter<>() {
            @Override
            public String toString(T value) {
                return value == null ? all : label.apply(value);
            }

            @Override
            public T fromString(String text) {
                return null; // la liste n'est pas éditable
            }
        });
        box.valueProperty().addListener((o, before, now) -> refresh());
        return box;
    }

    private boolean accepts(Card card) {
        return (rarity.getValue() == null || card.rarete() == rarity.getValue())
                && (family.getValue() == null || card.famille() == family.getValue())
                && card.nom().toLowerCase().contains(search.getText().strip().toLowerCase());
    }

    private void refresh() {
        duplicates.setVisible(recycling.isSelected());
        recycle.setVisible(recycling.isSelected());
        recycle.setDisable(returned.size() != RECYCLE_SIZE);
        if (album.isSelected()) showAlbum();
        else if (recycling.isSelected()) showSpare();
        else showMine();
    }

    private void showMine() {
        var cards = desk.game().cards();
        summary.setText("Deck : %d / %d. Clique une carte pour l'y mettre ou l'en retirer.".formatted(desk.game().deck().size(), DECK_SIZE));
        grid.show(cards.stream().filter(this::accepts).toList(), Card::dansDeck, this::toggle);
    }

    private List<Card> spare() {
        return desk.game().cards().stream().filter(card -> !card.dansDeck()).toList();
    }

    private void showSpare() {
        summary.setText("%d / %d cartes à rendre. Celles de ton deck sont à l'abri.".formatted(returned.size(), RECYCLE_SIZE));
        grid.show(spare().stream().filter(this::accepts).toList(), card -> returned.contains(card.id()), card -> {
            if (!returned.remove(card.id()) && returned.size() < RECYCLE_SIZE) returned.add(card.id());
            refresh();
        });
    }

    /** Choisit les cartes possédées en plusieurs exemplaires, les plus communes d'abord. */
    private void pickDuplicates() {
        returned.clear();
        var kept = desk.game().deck().stream().map(Card::modele).collect(Collectors.toCollection(HashSet::new));
        spare().stream()
                .filter(card -> !card.modele().isEmpty())
                .sorted(Comparator.comparing(Card::rarete))
                .filter(card -> !kept.add(card.modele()))
                .limit(RECYCLE_SIZE)
                .forEach(card -> returned.add(card.id()));
        if (returned.isEmpty()) desk.toast("Aucun doublon pour l'instant.");
        refresh();
    }

    private void recycle() {
        Ui.when(desk.api().recycle(List.copyOf(returned)).thenCompose(done -> desk.game().refreshCards()), done -> {
            Sound.TEAR.play();
            returned.clear();
            desk.game().refreshProfile();
            desk.toast("Un booster t'attend à l'Atelier.");
            refresh();
        }, desk::error);
    }

    private void showAlbum() {
        var owned = desk.game().cards().stream().collect(Collectors.groupingBy(Card::modele, Collectors.counting()));
        summary.setText("%d créatures sur %d".formatted(catalogue.stream().filter(c -> owned.containsKey(c.modele())).count(), catalogue.size()));
        grid.getChildren().setAll(catalogue.stream().filter(this::accepts)
                .map(card -> owned.containsKey(card.modele()) ? new CardView(card, 158) : new CardView(card, 158).missing()).toList());
    }

    private void toggle(Card card) {
        List<Integer> deck = new ArrayList<>(desk.game().deck().stream().map(Card::id).toList());
        if (!card.dansDeck() && deck.size() == DECK_SIZE) {
            desk.error("Ton deck est plein : retire d'abord une carte.");
            return;
        }
        var changed = card.dansDeck()
                ? deck.stream().filter(id -> id != card.id()).toList()
                : Stream.concat(deck.stream(), Stream.of(card.id())).toList();
        Ui.when(desk.api().setDeck(changed).thenCompose(done -> desk.game().refreshCards()), done -> {}, desk::error);
    }
}
