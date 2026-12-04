#include <systemc>
#include <tlm>
#include <tlm_utils/simple_initiator_socket.h>
#include <tlm_utils/simple_target_socket.h>

#include <array>
#include <cstdint>
#include <iomanip>
#include <iostream>

class SignalWriter : public sc_core::sc_module {
public:
    SC_HAS_PROCESS(SignalWriter);

    explicit SignalWriter(sc_core::sc_module_name name)
        : sc_module(name), clk("clk"), out("out"), m_value(1) {
        SC_METHOD(write_signal);
        sensitive << clk.pos();
        dont_initialize();
    }

    sc_core::sc_in_clk clk;
    sc_core::sc_out<int> out;

private:
    void write_signal() {
        out.write(m_value);
        std::cout << "[sc_signal] write " << m_value
                  << " at " << sc_core::sc_time_stamp() << '\n';
        ++m_value;
    }

    int m_value;
};

class SignalReader : public sc_core::sc_module {
public:
    SC_HAS_PROCESS(SignalReader);

    explicit SignalReader(sc_core::sc_module_name name)
        : sc_module(name), in("in") {
        SC_METHOD(read_signal);
        sensitive << in;
        dont_initialize();
    }

    sc_core::sc_in<int> in;

private:
    void read_signal() {
        std::cout << "[sc_signal] read  " << in.read()
                  << " at " << sc_core::sc_time_stamp() << '\n';
    }
};

class FifoWriter : public sc_core::sc_module {
public:
    SC_HAS_PROCESS(FifoWriter);

    explicit FifoWriter(sc_core::sc_module_name name)
        : sc_module(name), out("out") {
        SC_THREAD(write_messages);
    }

    sc_core::sc_fifo_out<int> out;

private:
    void write_messages() {
        for (int value = 100; value < 103; ++value) {
            out.write(value);
            std::cout << "[sc_fifo]  write " << value
                      << " at " << sc_core::sc_time_stamp() << '\n';
            wait(2, sc_core::SC_NS);
        }
    }
};

class FifoReader : public sc_core::sc_module {
public:
    SC_HAS_PROCESS(FifoReader);

    explicit FifoReader(sc_core::sc_module_name name)
        : sc_module(name), in("in") {
        SC_THREAD(read_messages);
    }

    sc_core::sc_fifo_in<int> in;

private:
    void read_messages() {
        for (int i = 0; i < 3; ++i) {
            const int value = in.read();
            std::cout << "[sc_fifo]  read  " << value
                      << " at " << sc_core::sc_time_stamp() << '\n';
        }
    }
};

class TlmTarget : public sc_core::sc_module {
public:
    tlm_utils::simple_target_socket<TlmTarget> socket;

    explicit TlmTarget(sc_core::sc_module_name name)
        : sc_module(name), socket("socket"), m_memory{} {
        socket.register_b_transport(this, &TlmTarget::b_transport);
    }

private:
    void b_transport(tlm::tlm_generic_payload& trans, sc_core::sc_time& delay) {
        const std::uint64_t address = trans.get_address();
        const unsigned int length = trans.get_data_length();
        unsigned char* data = trans.get_data_ptr();

        if (data == nullptr || address > m_memory.size() ||
            length > m_memory.size() - static_cast<std::size_t>(address)) {
            trans.set_response_status(tlm::TLM_ADDRESS_ERROR_RESPONSE);
            return;
        }

        if (trans.is_write()) {
            for (unsigned int i = 0; i < length; ++i) {
                m_memory[static_cast<std::size_t>(address) + i] = data[i];
            }
        } else if (trans.is_read()) {
            for (unsigned int i = 0; i < length; ++i) {
                data[i] = m_memory[static_cast<std::size_t>(address) + i];
            }
        } else {
            trans.set_response_status(tlm::TLM_COMMAND_ERROR_RESPONSE);
            return;
        }

        std::uint32_t word = 0;
        for (unsigned int i = 0; i < length && i < sizeof(word); ++i) {
            word |= static_cast<std::uint32_t>(data[i]) << (8 * i);
        }
        std::cout << "[TLM]      target "
                  << (trans.is_write() ? "write" : "read ")
                  << " address=0x" << std::hex << address
                  << " data=0x" << std::setw(8) << std::setfill('0') << word
                  << std::dec << std::setfill(' ') << '\n';

        delay += sc_core::sc_time(2, sc_core::SC_NS);
        trans.set_response_status(tlm::TLM_OK_RESPONSE);
    }

    std::array<unsigned char, 64> m_memory;
};

class TlmInitiator : public sc_core::sc_module {
public:
    SC_HAS_PROCESS(TlmInitiator);
    sc_core::sc_in_clk clk;
    tlm_utils::simple_initiator_socket<TlmInitiator> socket;

    explicit TlmInitiator(sc_core::sc_module_name name)
        : sc_module(name), clk("clk"), socket("socket") {
        SC_THREAD(send_transactions);
    }

private:
    void send_transactions() {
        for (unsigned int id = 0; id < 3; ++id) {
            wait(clk.posedge_event());

            unsigned char data[4] = {
                static_cast<unsigned char>(0x10 + id), 0x56, 0x34, 0x12
            };
            tlm::tlm_generic_payload trans;
            trans.set_command(tlm::TLM_WRITE_COMMAND);
            trans.set_address(id * sizeof(data));
            trans.set_data_ptr(data);
            trans.set_data_length(sizeof(data));
            trans.set_streaming_width(sizeof(data));

            sc_core::sc_time delay = sc_core::SC_ZERO_TIME;
            socket->b_transport(trans, delay);
            if (trans.is_response_error()) {
                SC_REPORT_ERROR("TlmInitiator", trans.get_response_string().c_str());
            }
            std::cout << "[TLM]      initiator completed id " << id
                      << " at " << sc_core::sc_time_stamp() + delay << '\n';
            wait(delay);
        }
    }
};

class CommunicationExamples : public sc_core::sc_module {
public:
    explicit CommunicationExamples(sc_core::sc_module_name name)
        : sc_module(name), clk("clk", 1, sc_core::SC_NS),
          signal("signal"), fifo("fifo", 2),
          signal_writer("signal_writer"), signal_reader("signal_reader"),
          fifo_writer("fifo_writer"), fifo_reader("fifo_reader"),
          tlm_target("tlm_target"), tlm_initiator("tlm_initiator") {
        signal_writer.clk(clk);
        signal_writer.out(signal);
        signal_reader.in(signal);

        fifo_writer.out(fifo);
        fifo_reader.in(fifo);

        tlm_initiator.clk(clk);
        tlm_initiator.socket.bind(tlm_target.socket);
    }

private:
    sc_core::sc_clock clk;
    sc_core::sc_signal<int> signal;
    sc_core::sc_fifo<int> fifo;
    SignalWriter signal_writer;
    SignalReader signal_reader;
    FifoWriter fifo_writer;
    FifoReader fifo_reader;
    TlmTarget tlm_target;
    TlmInitiator tlm_initiator;
};

int sc_main(int, char**) {
    CommunicationExamples examples("examples");
    sc_core::sc_start(8, sc_core::SC_NS);
    return 0;
}
