#include <systemc>
#include <tlm>
#include <tlm_utils/simple_initiator_socket.h>
#include <tlm_utils/simple_target_socket.h>
#include <cstdint>
#include <iomanip>

using namespace std;
using namespace sc_core;
using namespace tlm;
using namespace tlm_utils;

class A : public sc_module {
    public:
        SC_HAS_PROCESS(A);
        A(sc_module_name name) : sc_module(name), m_clk("m_clk"), tx("tx") {
            SC_METHOD(main_loop);
            sensitive << m_clk.pos();
            dont_initialize();
        };
        ~A() = default;

    public:
        void main_loop();
        sc_in_clk m_clk;
        simple_initiator_socket<A> tx;
};

void A::main_loop()
{
    tlm_generic_payload pl;
    tlm_phase phase = BEGIN_REQ;
    sc_time time = SC_ZERO_TIME;
    pl.set_command(TLM_WRITE_COMMAND);
    pl.set_address(0x10000);
    pl.set_data_length(4);
    unsigned char data[4] = {0x78, 0x56, 0x34, 0x12};
    pl.set_data_ptr(data);
    pl.set_streaming_width(sizeof(data));
    tx->nb_transport_fw(pl, phase, time);
}

class B : public sc_module {
    public:
        SC_HAS_PROCESS(B);
        B(sc_module_name name) : sc_module(name), m_clk("m_clk"), rx("rx") {
            rx.register_nb_transport_fw(this, &B::rcv_from);
            SC_METHOD(main_loop);
            sensitive << m_clk.pos();
            dont_initialize();
        };
        ~B() = default;

    public:
        void main_loop();
        tlm_sync_enum rcv_from(tlm_generic_payload& pl, tlm_phase& phase, sc_time& time);
        sc_in_clk m_clk;
        simple_target_socket<B> rx;
};

void B::main_loop()
{
    cout << "time:" << sc_time_stamp() << ", B::main_loop" << endl;
}

tlm_sync_enum B::rcv_from(tlm_generic_payload& pl, tlm_phase& phase, sc_time& time)
{
    tlm_command cmd = pl.get_command();
    const unsigned char* data = pl.get_data_ptr();
    const unsigned int len = pl.get_data_length();
    std::uint32_t value = 0;
    for (unsigned int i = 0; i < len && i < sizeof(value); ++i) {
        value |= static_cast<std::uint32_t>(data[i]) << (8 * i);
    }

    cout << "time: " << sc_time_stamp() << ", B rcv cmd: "
         << ((cmd == TLM_READ_COMMAND) ? "read" : "write") << ", len: " << len << ", data = 0x"
         << std::hex << std::setw(8) << std::setfill('0') << value
         << std::dec << std::setfill(' ') << endl;
    pl.set_response_status(TLM_OK_RESPONSE);
    return TLM_COMPLETED;
}

class top : public sc_module {
    public:
        top(sc_module_name name)
            : sc_module(name), m_clk("clock", 1, SC_NS), a("tx"), b("rx") {
            a.m_clk(m_clk);
            b.m_clk(m_clk);

            a.tx.bind(b.rx);
        };

    public:
        sc_clock m_clk;
        A a;
        B b;
};


int sc_main(int argc, char* argv[])
{
    top top("top");
    sc_start(10, SC_NS);
    return 0;
}
