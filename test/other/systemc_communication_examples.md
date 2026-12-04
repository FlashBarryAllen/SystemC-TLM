# SystemC / TLM 模块间通信示例

下面用“发送整数、接收整数”的场景说明 `sc_signal`、`sc_fifo` 和 TLM socket 的用法。

## 1. `sc_signal`：传递信号值

`sc_signal<T>` 保存一个当前值。发送端写入，接收端可以监听变化。适合控制信号、状态和数据线。

```cpp
// Sender
sc_core::sc_out<int> out;

void run() {                 // 在 SC_THREAD 中
    out.write(7);
    wait(1, sc_core::SC_NS);
    out.write(9);
}

// Receiver
sc_core::sc_in<int> in;

void on_change() {           // 在 SC_METHOD 中
    std::cout << in.read() << '\n';
}

// Top 中绑定
sc_core::sc_signal<int> value;
sender.out(value);
receiver.in(value);
```

信号写入通常在当前仿真求值阶段结束后更新，接收端会在后续 delta cycle 观察到变化。

## 2. `sc_fifo`：传递排队的数据

FIFO 保存数据并保持顺序，适合生产者和消费者速率不同的情况。

```cpp
// Sender
sc_core::sc_fifo_out<int> out;

void run() {                 // 阻塞读写放在 SC_THREAD 中
    out.write(7);
    out.write(9);
}

// Receiver
sc_core::sc_fifo_in<int> in;

void run() {
    int value = in.read();   // FIFO 为空时等待
    std::cout << value << '\n';
}

// Top 中绑定
sc_core::sc_fifo<int> fifo("fifo", 4); // 深度为 4
sender.out(fifo);
receiver.in(fifo);
```

FIFO 满时 `write()` 会等待，空时 `read()` 会等待。在 `SC_METHOD` 中通常使用 `nb_write()` 和 `nb_read()`。

## 3. TLM socket：传递事务

TLM 常用于 CPU、DMA、内存和外设之间的读写事务。事务可以包含命令、地址、数据和长度。下面是阻塞式 `b_transport` 的核心用法。

### Initiator

```cpp
// 在 Initiator 的 SC_THREAD 中
tlm::tlm_generic_payload trans;
unsigned char data[4] = {0x78, 0x56, 0x34, 0x12};

trans.set_command(tlm::TLM_WRITE_COMMAND);
trans.set_address(0x10000);
trans.set_data_ptr(data);
trans.set_data_length(sizeof(data));
trans.set_streaming_width(sizeof(data));

sc_core::sc_time delay = sc_core::SC_ZERO_TIME;
socket->b_transport(trans, delay);
wait(delay);
```

### Target

```cpp
void b_transport(tlm::tlm_generic_payload& trans,
                 sc_core::sc_time& delay) {
    if (trans.is_write()) {
        auto* data = trans.get_data_ptr();
        // 根据 trans.get_address() 和 trans.get_data_length() 处理写入
    }

    delay += sc_core::sc_time(10, sc_core::SC_NS);
    trans.set_response_status(tlm::TLM_OK_RESPONSE);
}
```

在 Top 中绑定 Initiator 和 Target 的 socket：

```cpp
initiator.socket.bind(target.socket);
```

`b_transport` 用单次调用完成事务；`nb_transport_fw/bw` 可以把事务拆成多个阶段来建模。[TLM 2.0 LRM](https://www.accellera.org/images/downloads/standards/systemc/TLM_2_0_LRM.pdf)

## 选择方式

- 单个信号值：`sc_signal`
- 有缓冲的消息流：`sc_fifo`
- 带地址和命令的内存访问：TLM socket
