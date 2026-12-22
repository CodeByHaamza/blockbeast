package fr.blockbeast.ui;

import fr.blockbeast.model.Card;
import java.util.Comparator;
import java.util.List;
import java.util.function.Consumer;
import java.util.function.Predicate;
import javafx.geometry.Bounds;
import javafx.scene.Node;
import javafx.scene.Parent;
import javafx.scene.control.ScrollPane;
import javafx.scene.input.KeyEvent;
import javafx.scene.layout.FlowPane;

/** Une grille de cartes que l'on parcourt avec les flèches du clavier. */
public final class CardGrid extends FlowPane {
    private final double cardWidth;

    public CardGrid(double cardWidth) {
        super(12, 12);
        this.cardWidth = cardWidth;
        getStyleClass().add("grille");
        addEventFilter(KeyEvent.KEY_PRESSED, this::navigate);
    }

    /** Affiche les cartes ; {@code chosen} dit lesquelles sont cerclées. */
    public void show(List<Card> cards, Predicate<Card> chosen, Consumer<Card> picked) {
        int focused = getChildren().stream().filter(Node::isFocused).findFirst().map(getChildren()::indexOf).orElse(-1);
        getChildren().setAll(cards.stream().map(card -> {
            var view = new CardView(card, cardWidth).onPick(() -> picked.accept(card));
            view.setChosen(chosen.test(card));
            return view;
        }).toList());
        if (focused >= 0 && focused < getChildren().size()) getChildren().get(focused).requestFocus();
    }

    private void navigate(KeyEvent event) {
        int index = -1;
        for (int i = 0; i < getChildren().size(); i++) if (getChildren().get(i).isFocused()) index = i;
        if (index < 0) return;
        Node target = switch (event.getCode()) {
            case LEFT -> at(index - 1);
            case RIGHT -> at(index + 1);
            case UP -> nearest(index, -1);
            case DOWN -> nearest(index, 1);
            default -> null;
        };
        if (target == null) return;
        Sound.CLICK.play();
        target.requestFocus();
        reveal(target);
        event.consume();
    }

    private Node at(int index) {
        return index >= 0 && index < getChildren().size() ? getChildren().get(index) : null;
    }

    /** La carte de la ligne voisine la plus proche, au-dessus (-1) ou en dessous (1). */
    private Node nearest(int index, int direction) {
        Bounds from = at(index).getBoundsInParent();
        double step = from.getHeight() / 2;
        return getChildren().stream()
                .filter(n -> (n.getBoundsInParent().getCenterY() - from.getCenterY()) * direction > step)
                .min(Comparator.comparingDouble(n -> Math.abs(n.getBoundsInParent().getCenterY() - from.getCenterY()) * 10
                        + Math.abs(n.getBoundsInParent().getCenterX() - from.getCenterX())))
                .orElse(null);
    }

    /** Fait défiler le panneau jusqu'à la carte visée. */
    private void reveal(Node card) {
        Parent parent = getParent();
        while (parent != null && !(parent instanceof ScrollPane)) parent = parent.getParent();
        if (!(parent instanceof ScrollPane pane)) return;
        double hidden = getHeight() - pane.getViewportBounds().getHeight();
        if (hidden > 0) pane.setVvalue(Math.clamp((card.getBoundsInParent().getCenterY() - pane.getViewportBounds().getHeight() / 2) / hidden, 0, 1));
    }
}
