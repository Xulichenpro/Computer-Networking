#pragma once

#include "byte_stream.hh"
#include "tcp_receiver_message.hh"
#include "tcp_sender_message.hh"

#include <cstdint>
#include <functional>
#include <iostream>
#include <list>
#include <memory>
#include <optional>
#include <queue>

class Timer
{
public:
  Timer( uint64_t initial_RTO_ms ) : rto_( initial_RTO_ms ) {}

  void start()
  {
    running_ = true;
    ms_elapsed_ = 0;
  }
  void stop()
  {
    running_ = false;
    ms_elapsed_ = 0;
  }
  void tick( uint64_t ms )
  {
    if ( running_ )
      ms_elapsed_ += ms;
  }

  bool is_running() const { return running_; }
  bool is_expired() const { return ms_elapsed_ >= rto_ && running_; }

  uint64_t get_rto() const { return rto_; }
  void set_rto( uint64_t rto )
  {
    if ( !running_ )
      rto_ = rto;
  }

private:
  bool running_ = false;
  uint64_t ms_elapsed_ = 0;
  uint64_t rto_;
};

class TCPSender
{
public:
  /* Construct TCP sender with given default Retransmission Timeout and possible ISN */
  TCPSender( ByteStream&& input, Wrap32 isn, uint64_t initial_RTO_ms )
    : input_( std::move( input ) ), isn_( isn ), initial_RTO_ms_( initial_RTO_ms ), timer_( initial_RTO_ms )
  {}

  /* Generate an empty TCPSenderMessage */
  TCPSenderMessage make_empty_message() const;

  /* Receive and process a TCPReceiverMessage from the peer's receiver */
  void receive( const TCPReceiverMessage& msg );

  /* Type of the `transmit` function that the push and tick methods can use to send messages */
  using TransmitFunction = std::function<void( const TCPSenderMessage& )>;

  /* Push bytes from the outbound stream */
  void push( const TransmitFunction& transmit );

  /* Time has passed by the given # of milliseconds since the last time the tick() method was called */
  void tick( uint64_t ms_since_last_tick, const TransmitFunction& transmit );

  // Accessors
  uint64_t sequence_numbers_in_flight() const;  // How many sequence numbers are outstanding?
  uint64_t consecutive_retransmissions() const; // How many consecutive *re*transmissions have happened?
  Writer& writer() { return input_.writer(); }
  const Writer& writer() const { return input_.writer(); }

  // Access input stream reader, but const-only (can't read from outside)
  const Reader& reader() const { return input_.reader(); }

private:
  // Variables initialized in constructor
  ByteStream input_;
  Wrap32 isn_;
  uint64_t initial_RTO_ms_;
  Timer timer_;

  uint64_t sender_base_ {};
  uint64_t unack_length_ {};
  uint64_t cur_index_ {};
  std::queue<TCPSenderMessage> unack_message_ {};

  uint64_t receiver_window_size_ { 1 };
  uint64_t pre_window_size_ { 1 };
  uint64_t outstanding_seq_num_ {};
  uint64_t consecutive_retrans_num_ {};

  bool fin_sent_ {};
  bool rst_set_ {};
};
