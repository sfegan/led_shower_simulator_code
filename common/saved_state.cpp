#include <algorithm>
#include <vector>

#include <pico/stdlib.h>
#include <pico/flash.h>
#include <hardware/flash.h>
#include <hardware/sync.h>

#include "build_date.hpp"
#include "saved_state.hpp"

namespace {
    static BuildDate build_date(__DATE__,__TIME__);

    // Layout of each slot, in 32-bit words. The payload consists of a record
    // for each supplier: id, version, number of values, values ...
    enum HeaderWords {
        HW_MAGIC,
        HW_APPLICATION_ID,
        HW_SEQUENCE,
        HW_PAYLOAD_WORDS,
        HW_CRC,
        HW_NUM_WORDS // MUST BE LAST ITEM IN LIST
    };

    constexpr uint32_t SLOT_MAGIC = 0x31535653; // "SVS1"
    constexpr size_t RECORD_HEADER_WORDS = 3;

    // The last sector of the flash is erased systematically by the UF2
    // bootloader as there is something stored there (as seen with uf2conv.py),
    // so it is left unused. See RP2350-E10 erratum for more details.
    constexpr size_t RESERVED_SIZE = FLASH_SECTOR_SIZE;

    constexpr size_t round_up(size_t value, size_t unit) {
        return ((value + unit - 1)/unit)*unit;
    }
}

SavedStateSupplierConsumer::~SavedStateSupplierConsumer()
{
    // nothing to see here
}

bool SavedStateSupplierConsumer::save_this_state(const char*& error)
{
    if(saved_state_manager_ == nullptr) {
        error = "nowhere to save";
        return false;
    }
    bool saved = saved_state_manager_->save_state_of(this);
    error = saved_state_manager_->last_error();
    return saved;
}

SavedStateManager::SavedStateManager(uint32_t application_id,
        size_t max_state_size_words, size_t region_offset):
    application_id_(application_id),
    slot_size_(round_up((HW_NUM_WORDS + max_state_size_words)*sizeof(uint32_t),
        FLASH_SECTOR_SIZE)),
    slot_offset_(PICO_FLASH_SIZE_BYTES - RESERVED_SIZE
        - round_up(region_offset, FLASH_SECTOR_SIZE) - 2*slot_size_)
{
    // nothing to see here
}

SavedStateManager::~SavedStateManager()
{
    // nothing to see here
}

void SavedStateManager::add_saved_state_supplier(SavedStateSupplierConsumer* supplier)
{
    if(supplier) {
        suppliers_.push_back(supplier);
        supplier->saved_state_manager_ = this;
    }
}

void SavedStateManager::prepare_for_flash_write()
{
    // nothing to see here
}

bool SavedStateManager::is_core1_running()
{
    return false;
}

const uint32_t* SavedStateManager::slot_address(int islot) const
{
    return reinterpret_cast<const uint32_t*>(XIP_BASE + slot_offset_ + islot*slot_size_);
}

uint32_t SavedStateManager::calculate_crc(const uint32_t* slot, size_t payload_words)
{
    // Standard CRC-32 of the header (except for the CRC itself) and payload
    uint32_t crc = 0xFFFFFFFF;
    for(size_t iword=0; iword<HW_NUM_WORDS+payload_words; ++iword) {
        if(iword == HW_CRC) {
            continue;
        }
        crc ^= slot[iword];
        for(int ibit=0; ibit<32; ++ibit) {
            crc = (crc>>1) ^ ((crc&1) ? 0xEDB88320 : 0);
        }
    }
    return ~crc;
}

bool SavedStateManager::is_slot_valid(int islot) const
{
    const uint32_t* slot = slot_address(islot);
    return slot[HW_MAGIC] == SLOT_MAGIC
        and slot[HW_APPLICATION_ID] == application_id_
        and slot[HW_PAYLOAD_WORDS] <= slot_size_/sizeof(uint32_t) - HW_NUM_WORDS
        and slot[HW_CRC] == calculate_crc(slot, slot[HW_PAYLOAD_WORDS]);
}

int SavedStateManager::newest_slot() const
{
    bool valid0 = is_slot_valid(0);
    bool valid1 = is_slot_valid(1);
    if(valid0 and valid1) {
        // Signed difference so that wrap around is handled correctly
        int32_t diff = slot_address(1)[HW_SEQUENCE] - slot_address(0)[HW_SEQUENCE];
        return diff > 0 ? 1 : 0;
    }
    return valid0 ? 0 : (valid1 ? 1 : -1);
}

// Must only be called when it is safe, i.e. when nothing else can run from flash
void SavedStateManager::do_flash_write(void* param)
{
    const FlashWrite* write = static_cast<const FlashWrite*>(param);
    flash_range_erase(write->offset, write->erase_size);
    flash_range_program(write->offset, write->data, write->data_size);
}

void SavedStateManager::append_record(std::vector<uint32_t>& slot,
    SavedStateSupplierConsumer* supplier)
{
    auto values = supplier->get_saved_state();
    slot.push_back(supplier->get_supplier_id());
    slot.push_back(supplier->get_version());
    slot.push_back(values.size());
    slot.insert(slot.end(), values.begin(), values.end());
}

bool SavedStateManager::save_state()
{
    std::vector<uint32_t> slot(HW_NUM_WORDS);
    for(auto* supplier : suppliers_) {
        append_record(slot, supplier);
    }
    return write_slot(slot);
}

bool SavedStateManager::save_state_of(SavedStateSupplierConsumer* supplier)
{
    // Copy the records of all others from flash, including any that are not known to
    // this version of the program
    std::vector<uint32_t> slot(HW_NUM_WORDS);
    bool replaced = false;
    int inewest = newest_slot();
    if(inewest >= 0) {
        const uint32_t* record = slot_address(inewest) + HW_NUM_WORDS;
        size_t words_left = slot_address(inewest)[HW_PAYLOAD_WORDS];
        while(words_left >= RECORD_HEADER_WORDS
                and record[2] <= words_left - RECORD_HEADER_WORDS) {
            const size_t record_words = RECORD_HEADER_WORDS + record[2];
            if(int32_t(record[0]) != supplier->get_supplier_id()) {
                slot.insert(slot.end(), record, record + record_words);
            } else if(not replaced) {
                append_record(slot, supplier);
                replaced = true;
            }
            record += record_words;
            words_left -= record_words;
        }
    }
    if(not replaced) {
        append_record(slot, supplier);
    }
    return write_slot(slot);
}

bool SavedStateManager::write_slot(std::vector<uint32_t>& slot)
{
    if(slot.size()*sizeof(uint32_t) > slot_size_) {
        return fail("too much data");
    }

    int inewest = newest_slot();
    int islot = (inewest == 0) ? 1 : 0;
    size_t payload_words = slot.size() - HW_NUM_WORDS;

    slot[HW_MAGIC] = SLOT_MAGIC;
    slot[HW_APPLICATION_ID] = application_id_;
    slot[HW_SEQUENCE] = (inewest < 0) ? 0 : slot_address(inewest)[HW_SEQUENCE] + 1;
    slot[HW_PAYLOAD_WORDS] = payload_words;
    slot[HW_CRC] = calculate_crc(slot.data(), payload_words);

    // Flash is programmed in whole pages
    slot.resize(round_up(slot.size()*sizeof(uint32_t), FLASH_PAGE_SIZE)/sizeof(uint32_t),
        0xFFFFFFFF);

    FlashWrite write;
    write.offset = slot_offset_ + islot*slot_size_;
    write.erase_size = slot_size_;
    write.data = reinterpret_cast<const uint8_t*>(slot.data());
    write.data_size = slot.size()*sizeof(uint32_t);

    prepare_for_flash_write();

    if(is_core1_running()) {
        // Stops core 1 and disables interrupts on this core
        if(flash_safe_execute(do_flash_write, &write, 1000) != PICO_OK) {
            return fail("could not pause core 1");
        }
    } else {
        // flash_safe_execute refuses to run if core 1 has not registered with
        // it, even if it was never started, so disable the interrupts here
        uint32_t interrupts = save_and_disable_interrupts();
        do_flash_write(&write);
        restore_interrupts(interrupts);
    }

    if(not std::equal(slot.begin(), slot.end(), slot_address(islot))) {
        return fail("verification failed");
    }

    last_error_ = "";
    return true;
}

bool SavedStateManager::load_state()
{
    int islot = newest_slot();
    if(islot < 0) {
        return fail("no valid saved state");
    }

    // The records are in the order in which they were first saved, but must be loaded in
    // that of the suppliers, as the limits of some depend on the values of others
    std::vector<const uint32_t*> records;
    const uint32_t* record = slot_address(islot) + HW_NUM_WORDS;
    size_t words_left = slot_address(islot)[HW_PAYLOAD_WORDS];
    while(words_left >= RECORD_HEADER_WORDS) {
        const size_t size = record[2];
        words_left -= RECORD_HEADER_WORDS;
        if(size > words_left) {
            return fail("saved state is malformed");
        }
        records.push_back(record);
        record += RECORD_HEADER_WORDS + size;
        words_left -= size;
    }

    size_t num_loaded = 0;
    for(auto* supplier : suppliers_) {
        for(const uint32_t* r : records) {
            if(int32_t(r[0]) == supplier->get_supplier_id()
                and int32_t(r[1]) == supplier->get_version()
                and supplier->set_saved_state(std::vector<int32_t>(
                    r + RECORD_HEADER_WORDS, r + RECORD_HEADER_WORDS + r[2])))
            {
                ++num_loaded;
            }
        }
    }

    if(num_loaded != records.size()) {
        return fail("some of the saved state was not used");
    }
    last_error_ = "";
    return true;
}
