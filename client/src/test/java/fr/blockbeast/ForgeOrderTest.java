package fr.blockbeast;

import static org.junit.jupiter.api.Assertions.assertEquals;

import fr.blockbeast.model.ForgeOrder;
import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Map;
import java.util.regex.Pattern;
import java.util.stream.Collectors;
import org.junit.jupiter.api.Test;

class ForgeOrderTest {
    private static final Pattern CONSTANT = Pattern.compile("#define (FORGE_\\w+|CARD_NAME_MAX) (\\d+)");

    /** Un curseur qui dépasse les bornes du serveur laisse composer une carte que la forge refusera. */
    @Test
    void allowsExactlyWhatTheServerAllows() throws IOException {
        var server = CONSTANT.matcher(Files.readString(Path.of("../server/include/rules.h"))).results()
                .collect(Collectors.toMap(m -> m.group(1), m -> Integer.valueOf(m.group(2))));
        assertEquals(server, Map.of(
                "FORGE_BUDGET", ForgeOrder.BUDGET, "CARD_NAME_MAX", ForgeOrder.NAME_MAX,
                "FORGE_ATK_MIN", ForgeOrder.ATK.min(), "FORGE_ATK_MAX", ForgeOrder.ATK.max(),
                "FORGE_DEF_MIN", ForgeOrder.DEF.min(), "FORGE_DEF_MAX", ForgeOrder.DEF.max(),
                "FORGE_HP_MIN", ForgeOrder.HP.min(), "FORGE_HP_MAX", ForgeOrder.HP.max(),
                "FORGE_SPEED_MIN", ForgeOrder.SPEED.min(), "FORGE_SPEED_MAX", ForgeOrder.SPEED.max()));
    }
}
