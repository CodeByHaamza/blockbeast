package fr.blockbeast.ui;

import fr.blockbeast.model.Family;
import fr.blockbeast.model.Fight;
import fr.blockbeast.model.Player;
import java.time.Instant;
import java.time.ZoneId;
import java.time.format.DateTimeFormatter;
import java.util.List;
import java.util.Locale;
import javafx.beans.value.ChangeListener;
import javafx.beans.value.WeakChangeListener;
import javafx.collections.ListChangeListener;
import javafx.collections.WeakListChangeListener;
import javafx.scene.Node;
import javafx.scene.control.ToggleButton;
import javafx.scene.control.ToggleGroup;
import javafx.scene.layout.HBox;
import javafx.scene.layout.VBox;

/** L'arène : choisir un adversaire et une équipe, revoir ses combats, viser la première place. */
final class ArenaPage extends HBox {
    private static final DateTimeFormatter DAY = DateTimeFormatter.ofPattern("d MMM à HH:mm", Locale.FRENCH).withZone(ZoneId.systemDefault());

    private final Desk desk;
    private final VBox opponents = new VBox(8);
    private final ToggleGroup chosen = new ToggleGroup();
    private final VBox history = new VBox(8);
    private final VBox ranking = new VBox(8);
    private final ListChangeListener<Object> playersChanged = change -> showOpponents();
    private final ChangeListener<Object> profileChanged = (o, before, now) -> refreshTables();

    ArenaPage(Desk desk) {
        super(18);
        this.desk = desk;
        var picker = new TeamPicker(desk.game().cards(), 118, "Lancer le défi", this::challenge);
        var left = new VBox(18, Ui.panel("Adversaire", opponents), Ui.panel("Ton équipe", picker), cycle());
        var right = new VBox(18, Ui.grow(Ui.panel("Classement", Ui.scroll(ranking))), Ui.grow(Ui.panel("Tes derniers combats", Ui.scroll(history))));
        right.setMinWidth(340);
        right.setMaxWidth(340);
        getChildren().addAll(Ui.grow(Ui.scroll(left)), right);
        desk.game().players().addListener(new WeakListChangeListener<>(playersChanged));
        desk.game().profile().addListener(new WeakChangeListener<>(profileChanged));
        showOpponents();
        refreshTables();
    }

    /** Le rappel du cycle des familles. */
    private static Node cycle() {
        var row = Ui.row(10);
        for (Family family : Family.values())
            row.getChildren().addAll(Icon.of(family).draw(20, family.color()), Ui.label(family.label(), "strong"), Ui.label("bat", "muted"));
        row.getChildren().addAll(Icon.of(Family.FANGS).draw(20, Family.FANGS.color()), Ui.label(Family.FANGS.label(), "strong"));
        return Ui.panel(null, row);
    }

    private void showOpponents() {
        String before = chosen.getSelectedToggle() == null ? null : (String) chosen.getSelectedToggle().getUserData();
        chosen.getToggles().clear();
        opponents.getChildren().clear();
        for (Player player : desk.game().players()) {
            var button = new ToggleButton(null, Ui.playerName(player.pseudo(), player.bot()));
            button.setMaxWidth(Double.MAX_VALUE);
            button.getStyleClass().add("ligne");
            button.setUserData(player.pseudo());
            button.setToggleGroup(chosen);
            button.setSelected(player.pseudo().equals(before));
            opponents.getChildren().add(button);
        }
        if (chosen.getSelectedToggle() == null && !chosen.getToggles().isEmpty()) chosen.selectToggle(chosen.getToggles().getFirst());
        if (opponents.getChildren().isEmpty())
            opponents.getChildren().add(Ui.paragraph("Personne à défier pour l'instant. Les bots arrivent dès que leur service tourne.", "muted"));
    }

    private void challenge(List<Integer> team) {
        if (chosen.getSelectedToggle() == null) {
            desk.error("Choisis d'abord un adversaire.");
            return;
        }
        String opponent = (String) chosen.getSelectedToggle().getUserData();
        Ui.when(desk.api().challenge(opponent, team), sent -> desk.toast("Défi envoyé à " + opponent + "."), desk::error);
    }

    private void refreshTables() {
        Ui.when(desk.api().leaderboard(), this::showRanking, desk::error);
        Ui.when(desk.api().history(), this::showHistory, desk::error);
    }

    private void showRanking(List<Player> players) {
        ranking.getChildren().clear();
        for (Player player : players) {
            var rank = Ui.label(String.valueOf(ranking.getChildren().size() + 1), "rang");
            rank.setMinWidth(26);
            var line = Ui.row(8, rank, Ui.playerName(player.pseudo(), player.bot()), Ui.spacer(),
                    Ui.label(player.victoires() + " V", "strong"), Ui.label(player.defaites() + " D", "muted"));
            if (player.pseudo().equals(desk.game().me())) line.getStyleClass().add("moi");
            ranking.getChildren().add(line);
        }
        if (players.isEmpty()) ranking.getChildren().add(Ui.paragraph("Aucun combat pour l'instant : la première place est libre.", "muted"));
    }

    private void showHistory(List<Fight> fights) {
        history.getChildren().setAll(fights.stream().map(ArenaPage::fightRow).toList());
        if (fights.isEmpty()) history.getChildren().add(Ui.paragraph("Tes combats s'afficheront ici.", "muted"));
    }

    private static Node fightRow(Fight fight) {
        var who = new VBox(Ui.label(fight.adversaire(), "strong"), Ui.label(DAY.format(Instant.ofEpochSecond(fight.horodatage())), "muted"));
        return Ui.row(8, who, Ui.spacer(), fight.victoire() ? Ui.label("Victoire", "pastille", "vert") : Ui.label("Défaite", "pastille", "rouge"));
    }
}
