package fr.blockbeast.ui;

import com.google.gson.GsonBuilder;
import com.google.gson.JsonParseException;
import com.google.gson.JsonParser;
import fr.blockbeast.model.Block;
import fr.blockbeast.model.Chain;
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.CompletableFuture;
import javafx.beans.value.ChangeListener;
import javafx.beans.value.WeakChangeListener;
import javafx.geometry.Pos;
import javafx.scene.Node;
import javafx.scene.control.Button;
import javafx.scene.control.Label;
import javafx.scene.control.ScrollPane;
import javafx.scene.control.TextArea;
import javafx.scene.control.ToggleButton;
import javafx.scene.input.KeyCode;
import javafx.scene.input.KeyEvent;
import javafx.scene.layout.HBox;
import javafx.scene.layout.Priority;
import javafx.scene.layout.VBox;

/** L'explorateur : lire les blocs, vérifier la chaîne soi-même, et essayer de la falsifier. */
final class ChainPage extends VBox {
    private static final int PAGE = 30;
    private static final int FULL_PAGE = 50;

    private final Desk desk;
    private final HBox strip = new HBox();
    private final ScrollPane scroll = new ScrollPane(strip);
    private final Label verdict = Ui.label("", "strong");
    private final Label details = Ui.label("", "mono");
    private final TextArea content = new TextArea();
    private final ToggleButton tamper = new ToggleButton("Essayer de tricher");
    private final Button mine;
    private final Button restore;
    private final ChangeListener<Number> newBlock = (o, before, now) -> loadLatest();

    /** Les blocs affichés, du plus ancien au plus récent ; en mode triche, une copie locale. */
    private List<Block> blocks = new ArrayList<>();
    private List<Block> original = List.of();
    private int selected;

    ChainPage(Desk desk) {
        super(14);
        this.desk = desk;
        mine = Ui.button("Miner à nouveau ce bloc", this::mineAgain);
        restore = Ui.button("Tout remettre", this::restore);
        strip.getStyleClass().add("chaine");
        strip.setAlignment(Pos.CENTER_LEFT);
        scroll.setVbarPolicy(ScrollPane.ScrollBarPolicy.NEVER);
        scroll.setFitToHeight(true);
        scroll.setMinHeight(190);
        scroll.setId("chaine");
        scroll.addEventFilter(KeyEvent.KEY_PRESSED, this::navigate);
        content.setWrapText(true);
        content.setId("contenu-bloc");
        tamper.setId("tricher");
        content.getStyleClass().add("mono");
        content.textProperty().addListener((o, before, now) -> edited(now));
        tamper.setOnAction(event -> {
            if (!tamper.isSelected()) restore();
            select(selected);
        });

        var fields = Ui.panel("Le bloc", details);
        var payload = Ui.panel("Son contenu", content, Ui.row(10, tamper, mine, restore));
        VBox.setVgrow(content, Priority.ALWAYS);
        var bottom = new HBox(18, Ui.grow(fields), Ui.grow(payload));
        fields.setPrefWidth(500);
        payload.setPrefWidth(500);
        VBox.setVgrow(bottom, Priority.ALWAYS);
        getChildren().addAll(
                Ui.row(12, Ui.label("La chaîne", "titre"), Ui.spacer(), Ui.button("Contrôle du serveur", this::askServer),
                        Ui.button("Vérifier sur mon ordinateur", this::checkHere, "primary")),
                verdict, scroll, bottom);
        verdict.setText("Chaque inscription, booster, forge, échange et combat est un bloc, lié au précédent par son empreinte.");
        desk.game().lastBlock().addListener(new WeakChangeListener<>(newBlock));
        loadLatest();
    }

    private void loadLatest() {
        if (tamper.isSelected()) return; // l'expérience en cours ne doit pas être écrasée
        Ui.when(desk.api().blocks(-1, PAGE), latest -> {
            if (tamper.isSelected()) return;
            blocks = new ArrayList<>(latest.reversed());
            original = List.copyOf(blocks);
            draw();
            select(blocks.size() - 1);
            strip.applyCss();
            scroll.applyCss();
            scroll.layout();
            scroll.setHvalue(1);
        }, desk::error);
    }

    // ------------------------------------------------------------- affichage

    private void draw() {
        strip.getChildren().clear();
        int fault = Chain.firstFault(blocks);
        for (int i = 0; i < blocks.size(); i++) {
            boolean broken = fault >= 0 && i >= fault;
            if (i > 0) strip.getChildren().add(link(broken && i > fault || broken && !blocks.get(i).follows(blocks.get(i - 1))));
            strip.getChildren().add(cube(i, broken));
        }
    }

    private static Node link(boolean broken) {
        var link = new javafx.scene.layout.Region();
        link.getStyleClass().addAll("maillon", broken ? "rompu" : "solide");
        return link;
    }

    private Node cube(int index, boolean broken) {
        Block block = blocks.get(index);
        var cube = new VBox(5, Ui.label("Bloc " + block.id(), "strong"), icon(block).draw(28, broken ? "#ff5d6c" : Theme.GOLD),
                Ui.label(block.auteur(), "muted"), Ui.label(block.computeHash().substring(0, 10), "mono"));
        cube.setAlignment(Pos.CENTER);
        cube.getStyleClass().addAll("cube", broken ? "rompu" : "solide");
        if (index == selected) cube.getStyleClass().add("choisi");
        cube.setFocusTraversable(true);
        cube.setOnMouseClicked(event -> {
            Sound.CLICK.play();
            select(index);
        });
        return cube;
    }

    private static Icon icon(Block block) {
        String text = block.contenu();
        if (text.contains("\"combat\"")) return Icon.SWORD;
        if (text.contains("\"echange\"")) return Icon.SWAP;
        if (text.contains("\"booster\"")) return Icon.PACK;
        if (text.contains("\"recyclage\"")) return Icon.CARDS;
        if (text.contains("\"forge\"")) return Icon.HAMMER;
        if (text.contains("\"inscription\"")) return Icon.PERSON;
        return Icon.CHAIN;
    }

    private void navigate(KeyEvent event) {
        int step = event.getCode() == KeyCode.LEFT ? -1 : event.getCode() == KeyCode.RIGHT ? 1 : 0;
        if (step == 0 || blocks.isEmpty()) return;
        select(Math.clamp(selected + step, 0, blocks.size() - 1));
        scroll.setHvalue((double) selected / Math.max(1, blocks.size() - 1));
        event.consume();
    }

    private void select(int index) {
        if (blocks.isEmpty()) return;
        selected = index;
        Block block = blocks.get(index);
        content.setText(tamper.isSelected() ? block.contenu() : pretty(block.contenu()));
        content.setEditable(tamper.isSelected());
        mine.setVisible(tamper.isSelected());
        restore.setVisible(tamper.isSelected());
        describe();
        draw();
    }

    private void describe() {
        Block block = blocks.get(selected);
        String computed = block.computeHash();
        details.setText("""
                numéro       %d
                auteur       %s
                nonce        %d

                précédent    %s
                             %s

                empreinte    %s
                annoncée     %s

                empreinte    %s
                recalculée   %s

                %s""".formatted(block.id(), block.auteur(), block.nonce(),
                block.precedent().substring(0, 32), block.precedent().substring(32), block.hash().substring(0, 32), block.hash().substring(32),
                computed.substring(0, 32), computed.substring(32),
                block.isIntact() ? "Les deux coïncident : ce bloc est intact." : "Elles diffèrent : ce bloc a été modifié."));
    }

    private static String pretty(String json) {
        try {
            return new GsonBuilder().setPrettyPrinting().create().toJson(JsonParser.parseString(json));
        } catch (JsonParseException e) {
            return json;
        }
    }

    // --------------------------------------------------------------- triche

    private void edited(String text) {
        if (!tamper.isSelected() || blocks.isEmpty() || text.equals(blocks.get(selected).contenu())) return;
        if (Chain.firstFault(blocks) < 0) Sound.BREAK.play();
        blocks.set(selected, blocks.get(selected).withContent(text));
        describe();
        draw();
        explain();
    }

    private void mineAgain() {
        String previous = selected == 0 ? blocks.getFirst().precedent() : blocks.get(selected - 1).computeHash();
        blocks.set(selected, blocks.get(selected).mineAgain(previous));
        Sound.FORGE.play();
        describe();
        draw();
        explain();
    }

    private void explain() {
        int fault = Chain.firstFault(blocks);
        if (fault >= 0) say("Le bloc " + blocks.get(fault).id() + " ne tient plus, ni aucun de ceux qui suivent.", false);
        else if (blocks.equals(original)) say("Chaîne intacte.", true);
        else say("Ta copie se tient à nouveau, mais son dernier bloc n'est plus celui des autres joueurs : la fraude se voit.", false);
    }

    private void restore() {
        blocks = new ArrayList<>(original);
        select(Math.min(selected, blocks.size() - 1));
        say("Chaîne intacte.", true);
    }

    // ------------------------------------------------------------ contrôles

    private void say(String text, boolean good) {
        verdict.setText(text);
        verdict.getStyleClass().removeAll("bon", "mauvais");
        verdict.getStyleClass().add(good ? "bon" : "mauvais");
    }

    private void askServer() {
        Ui.when(desk.api().verifyChain(),
                v -> say(v.valide() ? "Le serveur a relu " + v.blocs() + " blocs : tout est en ordre." : "Bloc " + v.blocFautif() + " : " + v.message(), v.valide()),
                desk::error);
    }

    private void checkHere() {
        say("Téléchargement de la chaîne…", true);
        Ui.when(download(-1, new ArrayList<>()), all -> {
            int fault = Chain.firstFault(all);
            say(fault < 0 ? "Ton ordinateur a recalculé " + all.size() + " empreintes : la chaîne est intacte."
                    : "Le bloc " + all.get(fault).id() + " a été modifié !", fault < 0);
            (fault < 0 ? Sound.REVEAL : Sound.BREAK).play();
        }, desk::error);
    }

    /** Remonte la chaîne page par page jusqu'à la genèse, et la rend dans l'ordre. */
    private CompletableFuture<List<Block>> download(int before, List<Block> found) {
        return desk.api().blocks(before, FULL_PAGE).thenCompose(page -> {
            found.addAll(page);
            if (page.isEmpty() || page.getLast().id() == 0) return CompletableFuture.completedFuture(found.reversed());
            return download(page.getLast().id(), found);
        });
    }
}
