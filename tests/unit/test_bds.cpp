/*
 * Unit tests of the BDS register definitions (asterix/config/asterix_bds.xml,
 * install/config/asterix_bds.xml): the 19 BDS registers loaded as category 256.
 *
 * The definitions were standardized in commit "feat(bds): add missing asterix-specs BDS
 * registers and standardize definitions": 18 registers plus the 00 fallback, all fixed
 * 8-octet items, each carrying a trailing BDS field (bits 8..1, hex), with 64-bit
 * non-overlapping coverage per register.
 */
#include <algorithm>
#include <list>
#include <string>
#include <utility>
#include <vector>

#include "minitest.h"
#include "test_support.h"
#include "Category.h"
#include "DataItemDescription.h"
#include "DataItemFormat.h"
#include "DataItemFormatFixed.h"
#include "DataItemBits.h"

namespace {

// special category id for BDS registers (AsterixDefinition.h)
const int BDS_CAT = 256;

// the 19 BDS registers, ascending hex with 00 kept last, as in asterix_bds.xml
const char *BDS_REGISTERS[] = {
    "05", "06", "08", "09", "10", "17", "20", "30", "40",
    "44", "45", "50", "51", "52", "60", "61", "62", "65", "00"
};
const size_t BDS_REGISTER_COUNT =
    sizeof(BDS_REGISTERS) / sizeof(BDS_REGISTERS[0]);

// the trailing BDS field (bits 8..1, hex) of every register
const char *BDS_FIELD = "BDS";

// the DataItemDescription of a BDS register, or NULL when the register is missing.
// iterating m_lDataItems directly avoids getDataItemDescription() creating a new entry.
DataItemDescription *bdsRegister(const char *id) {
    AsterixDefinition &def = definitions();
    if (!def.CategoryDefined(BDS_CAT))
        return NULL;
    Category *cat = def.getCategory(BDS_CAT);
    for (std::list<DataItemDescription *>::iterator it = cat->m_lDataItems.begin();
         it != cat->m_lDataItems.end(); ++it) {
        if ((*it)->m_strID == id)
            return *it;
    }
    return NULL;
}

// the fixed format of a BDS register, or NULL
DataItemFormatFixed *bdsFormat(const char *id) {
    DataItemDescription *di = bdsRegister(id);
    if (di == NULL || di->m_pFormat == NULL || !di->m_pFormat->isFixed())
        return NULL;
    return static_cast<DataItemFormatFixed *>(di->m_pFormat);
}

// find a bits field by short name inside a fixed format
DataItemBits *findField(DataItemFormatFixed *fixed, const char *shortName) {
    for (std::list<DataItemFormat *>::iterator it = fixed->m_lSubItems.begin();
         it != fixed->m_lSubItems.end(); ++it) {
        DataItemBits *b = (DataItemBits *) (*it);
        if (b->m_strShortName == shortName)
            return b;
    }
    return NULL;
}

// all (from,to) bit ranges of a register, normalized so from <= to
std::vector<std::pair<int, int> > bitRanges(DataItemFormatFixed *fixed) {
    std::vector<std::pair<int, int> > ranges;
    for (std::list<DataItemFormat *>::iterator it = fixed->m_lSubItems.begin();
         it != fixed->m_lSubItems.end(); ++it) {
        DataItemBits *b = (DataItemBits *) (*it);
        int from = b->m_nFrom, to = b->m_nTo;
        if (from > to)
            std::swap(from, to);
        ranges.push_back(std::make_pair(from, to));
    }
    return ranges;
}

}  // namespace

TEST_CASE("bds: category 256 loads with all 19 registers") {
    parser();
    AsterixDefinition &def = definitions();
    CHECK(def.CategoryDefined(BDS_CAT));
    if (!def.CategoryDefined(BDS_CAT))
        return;
    Category *cat = def.getCategory(BDS_CAT);
    size_t found = 0;
    for (size_t i = 0; i < BDS_REGISTER_COUNT; i++) {
        bool present = false;
        for (std::list<DataItemDescription *>::iterator it = cat->m_lDataItems.begin();
             it != cat->m_lDataItems.end(); ++it) {
            if ((*it)->m_strID == BDS_REGISTERS[i]) {
                present = true;
                break;
            }
        }
        if (!present)
            CHECK_EQ(std::string("BDS register ") + BDS_REGISTERS[i] + " missing", std::string(""));
        else
            found++;
    }
    CHECK_EQ(found, BDS_REGISTER_COUNT);
}

TEST_CASE("bds: every register is a fixed 8-octet data item") {
    parser();
    for (size_t i = 0; i < BDS_REGISTER_COUNT; i++) {
        DataItemDescription *di = bdsRegister(BDS_REGISTERS[i]);
        if (di == NULL) {
            CHECK_EQ(std::string("BDS register ") + BDS_REGISTERS[i] + " missing", std::string(""));
            continue;
        }
        if (di->m_pFormat == NULL || !di->m_pFormat->isFixed()) {
            CHECK_EQ(std::string("BDS ") + BDS_REGISTERS[i] + " is not a fixed data item", std::string(""));
            continue;
        }
        DataItemFormatFixed *fixed = static_cast<DataItemFormatFixed *>(di->m_pFormat);
        if (fixed->m_nLength != 8)
            CHECK_EQ(std::string("BDS ") + BDS_REGISTERS[i] + " length " +
                         std::to_string(fixed->m_nLength),
                     std::string("8"));
    }
}

TEST_CASE("bds: every register ends with the BDS field at bits 8..1") {
    parser();
    for (size_t i = 0; i < BDS_REGISTER_COUNT; i++) {
        DataItemFormatFixed *fixed = bdsFormat(BDS_REGISTERS[i]);
        if (fixed == NULL) {
            CHECK_EQ(std::string("BDS register ") + BDS_REGISTERS[i] + " missing", std::string(""));
            continue;
        }
        std::list<DataItemFormat *>::reverse_iterator rit = fixed->m_lSubItems.rbegin();
        DataItemBits *last = (DataItemBits *) (*rit);
        if (last->m_strShortName != BDS_FIELD)
            CHECK_EQ(std::string("BDS ") + BDS_REGISTERS[i] + " last field " + last->m_strShortName,
                     std::string(BDS_FIELD));
        if (last->m_nFrom != 8 || last->m_nTo != 1)
            CHECK_EQ(std::string("BDS ") + BDS_REGISTERS[i] + " BDS field bits " +
                         std::to_string(last->m_nFrom) + ".." + std::to_string(last->m_nTo),
                     std::string("8..1"));
    }
}

TEST_CASE("bds: every bit 1..64 covered exactly once, no overlap, in every register") {
    parser();
    for (size_t i = 0; i < BDS_REGISTER_COUNT; i++) {
        DataItemFormatFixed *fixed = bdsFormat(BDS_REGISTERS[i]);
        if (fixed == NULL) {
            CHECK_EQ(std::string("BDS register ") + BDS_REGISTERS[i] + " missing", std::string(""));
            continue;
        }
        std::vector<std::pair<int, int> > ranges = bitRanges(fixed);
        std::vector<int> count(65, 0);  // bit 1..64
        for (size_t k = 0; k < ranges.size(); k++) {
            for (int b = ranges[k].first; b <= ranges[k].second; b++) {
                if (b < 1 || b > 64)
                    CHECK_EQ(std::string("BDS ") + BDS_REGISTERS[i] + " field bit out of range",
                             std::string(""));
                else
                    count[b]++;
            }
        }
        for (int b = 1; b <= 64; b++) {
            if (count[b] != 1)
                CHECK_EQ(std::string("BDS ") + BDS_REGISTERS[i] + " bit " + std::to_string(b) +
                             " covered " + std::to_string(count[b]) + " time(s)",
                         std::string("once"));
        }
    }
}

TEST_CASE("bds: well-known fields are present in the registers they belong to") {
    parser();
    // BDS 0,5 ADS-B airborne position: Type Code at bits 64..60
    DataItemBits *tc = findField(bdsFormat("05"), "TC");
    CHECK(tc != NULL);
    if (tc != NULL) {
        CHECK_EQ(tc->m_nFrom, 64);
        CHECK_EQ(tc->m_nTo, 60);
    }
    // BDS 1,0 Data link capability report: ACAS_OP at bit 49, SUBNET at 48..42
    DataItemBits *acas = findField(bdsFormat("10"), "ACAS_OP");
    CHECK(acas != NULL);
    if (acas != NULL) {
        CHECK_EQ(acas->m_nFrom, 49);
        CHECK_EQ(acas->m_nTo, 49);
    }
    DataItemBits *subnet = findField(bdsFormat("10"), "SUBNET");
    CHECK(subnet != NULL);
    if (subnet != NULL) {
        CHECK_EQ(subnet->m_nFrom, 48);
        CHECK_EQ(subnet->m_nTo, 42);
    }
    // BDS 1,7 Common usage GICB capability report: CAP_MAP at 64..41
    DataItemBits *cap = findField(bdsFormat("17"), "CAP_MAP");
    CHECK(cap != NULL);
    if (cap != NULL) {
        CHECK_EQ(cap->m_nFrom, 64);
        CHECK_EQ(cap->m_nTo, 41);
    }
    // BDS 3,0 ACAS active resolution advisory: RAC0 at bit 42, TID at 34..9
    DataItemBits *rac0 = findField(bdsFormat("30"), "RAC0");
    CHECK(rac0 != NULL);
    if (rac0 != NULL)
        CHECK_EQ(rac0->m_nFrom, 42);
    DataItemBits *tid = findField(bdsFormat("30"), "TID");
    CHECK(tid != NULL);
    if (tid != NULL) {
        CHECK_EQ(tid->m_nFrom, 34);
        CHECK_EQ(tid->m_nTo, 9);
    }
    // BDS 4,4 Meteorological routine air report: STATIC_AIR_TEMPERATURE 11-bit signed at 41..31
    DataItemBits *temp = findField(bdsFormat("44"), "STATIC_AIR_TEMPERATURE");
    CHECK(temp != NULL);
    if (temp != NULL) {
        CHECK_EQ(temp->m_nFrom, 41);
        CHECK_EQ(temp->m_nTo, 31);
        CHECK_EQ(temp->m_eEncoding, (int) DataItemBits::DATAITEM_ENCODING_SIGNED);
    }
    // BDS 6,1 ADS-B aircraft status: STATUS_DATA at bits 56..9
    DataItemBits *status = findField(bdsFormat("61"), "STATUS_DATA");
    CHECK(status != NULL);
    if (status != NULL) {
        CHECK_EQ(status->m_nFrom, 56);
        CHECK_EQ(status->m_nTo, 9);
    }
}

TEST_CASE("bds: rendering a field from the definition matches its bit layout") {
    parser();
    // BDS 0,5: TC is bits 64..60 (5 bits, unsigned) of the first byte.
    // byte 0xA5 = 10100101: bits 64..60 = 10100 binary = 20
    DataItemFormatFixed *fixed = bdsFormat("05");
    REQUIRE(fixed != NULL);
    DataItemBits *tc = findField(fixed, "TC");
    REQUIRE(tc != NULL);
    CHECK_EQ(render(tc, "A500000000000000", CAsterixFormat::EJSON), std::string("\"TC\":20,"));
    // byte 0x05 = 00000101: bits 64..60 = 00000 = 0
    CHECK_EQ(render(tc, "0500000000000000", CAsterixFormat::EJSON), std::string("\"TC\":0,"));
}
