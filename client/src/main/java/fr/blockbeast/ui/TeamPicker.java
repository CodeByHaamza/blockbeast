package fr.blockbeast.ui;

import fr.blockbeast.model.Card;
import java.util.ArrayList;
import java.util.List;
import java.util.function.Consumer;
import javafx.collections.ListChangeListener;
import javafx.collections.ObservableList;
import javafx.scene.control.Button;
import javafx.scene.layout.VBox;

/** Choisit trois cartes du deck. L'ordre compte : la première entre d'abord. */
public final class TeamPicker extends VBox {
    private static final int TEAM_SIZE = 3;

    private final ObservableList<Card> cards;
    private final List<Integer> team = new ArrayList<>();
    private final CardGrid grid;
    private final Button confirm;

    public TeamPicker(ObservableList<Card> cards, double cardWidth, String action, Consumer<List<Integer>> chosen) {
        super(12);
        this.cards = cards;
        grid = new CardGrid(cardWidth);
        confirm = Ui.button(action, () -> chosen.accept(List.copyOf(team)), "primary");
        getChildren().addAll(Ui.label("Choisis trois cartes de ton deck, dans leur ordre d'entrée.", "muted"), grid, confirm);
        // Référence faible : un sélecteur fermé ne doit pas rester en mémoire.
        cards.addListener(new javafx.collections.WeakListChangeListener<>(changed));
        reset();
    }

    private final ListChangeListener<Card> changed = change -> reset();

    private List<Card> deck() {
        return cards.stream().filter(Card::dansDeck).toList();
    }

    private void reset() {
        team.clear();
        deck().stream().limit(TEAM_SIZE).map(Card::id).forEach(team::add);
        refresh();
    }

    private void toggle(Card card) {
        if (!team.remove(Integer.valueOf(card.id())) && team.size() < TEAM_SIZE) team.add(card.id());
        refresh();
    }

    private void refresh() {
        grid.show(deck(), card -> team.contains(card.id()), this::toggle);
        confirm.setDisable(team.size() != TEAM_SIZE);
    }
}
