package fr.blockbeast;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

import fr.blockbeast.model.Block;
import fr.blockbeast.model.Chain;
import java.util.ArrayList;
import java.util.List;
import org.junit.jupiter.api.Test;

class ChainTest {
    private static Block draft(int id, String content) {
        return new Block(id, 1700000000L + id, "", 0, "", 1, "alice", content);
    }

    private static List<Block> chain() {
        var blocks = new ArrayList<Block>();
        String previous = Block.GENESIS_LINK;
        for (int id = 0; id < 4; id++) {
            blocks.add(draft(id, "{\"n\":" + id + "}").mineAgain(previous));
            previous = blocks.getLast().hash();
        }
        return blocks;
    }

    /** La même empreinte que dans server/tests/unit/test_blockchain.c : client et serveur s'accordent. */
    @Test
    void hashesLikeTheServer() {
        var block = new Block(7, 1700000000L, "a".repeat(64), 42, "", 3, "", "{\"action\":\"test\"}");
        assertEquals("258ef2cf81823eb4874a6ddfa1b08319696517043ab89b2a41d6119715c3f81a", block.computeHash());
    }

    @Test
    void anHonestChainIsAccepted() {
        assertEquals(-1, Chain.firstFault(chain()));
        assertEquals(-1, Chain.firstFault(chain().subList(2, 4)), "une fin de chaîne se vérifie aussi");
    }

    @Test
    void aChangedBlockIsFound() {
        var blocks = chain();
        blocks.set(1, blocks.get(1).withContent("{\"n\":99}"));
        assertFalse(blocks.get(1).isIntact());
        assertEquals(1, Chain.firstFault(blocks));
    }

    @Test
    void miningAgainOnlyMovesTheBreak() {
        var blocks = chain();
        blocks.set(1, blocks.get(1).withContent("{\"n\":99}").mineAgain(blocks.getFirst().hash()));
        assertTrue(blocks.get(1).isIntact());
        assertEquals(2, Chain.firstFault(blocks));
    }
}
