package fr.blockbeast.ui;

import fr.blockbeast.model.Card;
import fr.blockbeast.model.Family;
import fr.blockbeast.model.ForgeOrder;
import fr.blockbeast.model.Rarity;
import java.util.stream.Collectors;
import javafx.beans.value.ChangeListener;
import javafx.beans.value.WeakChangeListener;
import javafx.geometry.Pos;
import javafx.scene.Node;
import javafx.scene.control.Button;
import javafx.scene.control.Label;
import javafx.scene.control.ProgressBar;
import javafx.scene.control.Slider;
import javafx.scene.control.TextField;
import javafx.scene.control.TextFormatter;
import javafx.scene.control.ToggleButton;
import javafx.scene.control.ToggleGroup;
import javafx.scene.layout.GridPane;
import javafx.scene.layout.HBox;
import javafx.scene.layout.Priority;
import javafx.scene.layout.StackPane;
import javafx.scene.layout.VBox;

/** L'atelier : ouvrir un booster, ou forger sa propre créature. */
final class WorkshopPage extends HBox {
    /** Les chances de tirage, telles que le serveur les applique. */
    private static final String[] ODDS = {"39 %", "30 %", "15 %", "10 %", "5 %", "1 %"};

    private final Desk desk;
    private final Button open;
    private final Button forge;
    private final Label left = Ui.label("", "strong");
    private final TextField name = new TextField();
    private final Slider atk = slider(ForgeOrder.ATK, 45);
    private final Slider def = slider(ForgeOrder.DEF, 30);
    private final Slider hp = slider(ForgeOrder.HP, 90);
    private final Slider speed = slider(ForgeOrder.SPEED, 60);
    private final ToggleGroup families = new ToggleGroup();
    private final ProgressBar budget = new ProgressBar();
    private final Label cost = Ui.label("", "strong");
    private final StackPane preview = new StackPane();
    private final ChangeListener<Object> profileChanged = (o, before, now) -> refresh();

    WorkshopPage(Desk desk) {
        super(18);
        this.desk = desk;
        open = Ui.button("Ouvrir un booster", this::openBooster, "primary", "grand");
        open.setId("ouvrir");
        forge = Ui.button("Forger cette créature", this::forge, "primary");
        getChildren().addAll(boosterPanel(), forgePanel());
        desk.game().profile().addListener(new WeakChangeListener<>(profileChanged));
        refresh();
    }

    private Node boosterPanel() {
        var pack = Icon.PACK.draw(120, "#ff7a4d");
        var art = new StackPane(pack);
        art.getStyleClass().add("vitrine");
        VBox.setVgrow(art, Priority.ALWAYS);
        var odds = new GridPane();
        odds.setHgap(14);
        odds.setVgap(8);
        for (int i = 0; i < ODDS.length; i++) {
            var rarity = Rarity.values()[i];
            var chip = Ui.label(rarity.label(), "puce");
            chip.setStyle("-fx-background-color: " + rarity.color() + ";");
            odds.addRow(i % 3, Ui.row(8, chip, Ui.label(ODDS[i], "strong")));
        }
        var panel = Ui.panel("Booster", art, Ui.row(12, open, left),
                Ui.paragraph("Trois cartes, dont la dernière est au moins peu commune.", "muted"), odds);
        panel.setMinWidth(380);
        panel.setMaxWidth(380);
        return panel;
    }

    private Node forgePanel() {
        name.setPromptText("Nom de ta créature");
        name.setTextFormatter(new TextFormatter<>(change -> change.getControlNewText().length() <= ForgeOrder.NAME_MAX ? change : null));
        name.textProperty().addListener((o, before, now) -> refresh());
        var choices = new HBox(8);
        for (Family family : Family.values()) {
            var button = new ToggleButton(family.label(), Icon.of(family).draw(16, family.color()));
            button.setUserData(family);
            button.setToggleGroup(families);
            choices.getChildren().add(button);
        }
        families.selectToggle(families.getToggles().getFirst());
        families.selectedToggleProperty().addListener((o, before, now) -> {
            if (now == null) before.setSelected(true);
            else refresh();
        });
        budget.setMaxWidth(Double.MAX_VALUE);
        var settings = new VBox(12, name, choices,
                line("Attaque", atk), line("Défense", def), line("Points de vie", hp), line("Vitesse", speed),
                budget, cost, forge, Ui.paragraph("Forger coûte un booster. Attaque et défense pèsent plein tarif, les points de vie la moitié, la vitesse le quart.", "muted"));
        HBox.setHgrow(settings, Priority.ALWAYS);
        preview.setAlignment(Pos.TOP_CENTER);
        var panel = Ui.panel("Forge", Ui.row(24, settings, preview));
        return Ui.grow(panel);
    }

    private Slider slider(ForgeOrder.Range range, int value) {
        var slider = new Slider(range.min(), range.max(), value);
        slider.setBlockIncrement(1);
        slider.valueProperty().addListener((o, before, now) -> refresh());
        HBox.setHgrow(slider, Priority.ALWAYS);
        return slider;
    }

    private static Node line(String title, Slider slider) {
        var caption = Ui.label(title, "muted");
        caption.setMinWidth(92);
        var value = Ui.label("", "strong");
        value.setMinWidth(34);
        value.textProperty().bind(slider.valueProperty().asString("%.0f"));
        return Ui.row(10, caption, slider, value);
    }

    private ForgeOrder order() {
        return new ForgeOrder(name.getText().strip(), (int) Math.round(atk.getValue()), (int) Math.round(def.getValue()),
                (int) Math.round(hp.getValue()), (int) Math.round(speed.getValue()), (Family) families.getSelectedToggle().getUserData());
    }

    private void refresh() {
        if (families.getSelectedToggle() == null) return; // la page se construit encore
        var order = order();
        int boosters = desk.game().profile().get().boosters();
        left.setText(boosters + (boosters > 1 ? " disponibles" : " disponible"));
        open.setDisable(boosters == 0);
        budget.setProgress(Math.min(1, (double) order.cost() / ForgeOrder.BUDGET));
        budget.pseudoClassStateChanged(javafx.css.PseudoClass.getPseudoClass("depasse"), !order.affordable());
        cost.setText("Budget : %d / %d%s".formatted(order.cost(), ForgeOrder.BUDGET, order.affordable() ? "" : ", trop puissante"));
        forge.setDisable(boosters == 0 || !order.affordable() || order.name().isEmpty());
        preview.getChildren().setAll(new CardView(order.preview(), 230));
    }

    private void openBooster() {
        open.setDisable(true);
        var owned = desk.game().cards().stream().map(Card::modele).collect(Collectors.toSet());
        Ui.when(desk.api().openBooster(), cards -> {
            int boostersLeft = desk.game().profile().get().boosters() - 1;
            desk.open(new BoosterOpening(cards, owned, boostersLeft, this::openBooster, desk::closeOverlay));
            desk.game().refreshCards();
            desk.game().refreshProfile();
        }, error -> {
            desk.error(error);
            desk.closeOverlay();
            refresh();
        });
    }

    private void forge() {
        forge.setDisable(true);
        Ui.when(desk.api().forge(order()), card -> {
            Sound.FORGE.play();
            desk.toast(card.nom() + " rejoint ta collection.");
            name.clear();
            desk.game().refreshCards();
            desk.game().refreshProfile();
        }, error -> {
            desk.error(error);
            refresh();
        });
    }
}
