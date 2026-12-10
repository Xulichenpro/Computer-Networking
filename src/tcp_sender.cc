#include "tcp_sender.hh"
#include "tcp_config.hh"

#include <algorithm>
#include <utility>

uint64_t TCPSender::sequence_numbers_in_flight() const
{
  return next_seqno_ - ackno_;
}

uint64_t TCPSender::consecutive_retransmissions() const
{
  return consecutive_retransmissions_;
}

void TCPSender::push( const TransmitFunction& transmit )
{
  // A zero window permits a single probe, but remains zero for retransmission backoff.
  const uint64_t window = std::max<uint64_t>( window_size_, 1 );
  while ( !fin_sent_ && sequence_numbers_in_flight() < window ) {
    const uint64_t available = window - sequence_numbers_in_flight();
    auto message = make_empty_message();
    message.SYN = next_seqno_ == 0;
    read( input_.reader(), std::min( available - message.SYN, TCPConfig::MAX_PAYLOAD_SIZE ), message.payload );
    message.FIN = reader().is_finished() && message.sequence_length() < available;

    if ( message.sequence_length() == 0 ) {
      return;
    }

    fin_sent_ = message.FIN;
    next_seqno_ += message.sequence_length();
    outstanding_.push( { next_seqno_, std::move( message ) } );
    transmit( outstanding_.back().message );
  }
}

TCPSenderMessage TCPSender::make_empty_message() const
{
  return { .seqno = Wrap32::wrap( next_seqno_, isn_ ), .RST = input_.has_error() };
}

void TCPSender::receive( const TCPReceiverMessage& msg )
{
  if ( msg.RST ) {
    input_.set_error();
    return;
  }

  const uint64_t ackno = msg.ackno ? msg.ackno->unwrap( isn_, next_seqno_ ) : ackno_;
  if ( ackno < ackno_ || ackno > next_seqno_ ) {
    return;
  }

  window_size_ = msg.window_size;
  if ( ackno == ackno_ ) {
    return;
  }

  // A partial ACK advances the window, but we retransmit the original segment in full.
  ackno_ = ackno;
  while ( !outstanding_.empty() && outstanding_.front().end_seqno <= ackno_ ) {
    outstanding_.pop();
  }

  rto_ms_ = initial_RTO_ms_;
  elapsed_ms_ = 0;
  consecutive_retransmissions_ = 0;
}

void TCPSender::tick( uint64_t ms_since_last_tick, const TransmitFunction& transmit )
{
  if ( outstanding_.empty() ) {
    return;
  }

  if ( ms_since_last_tick < rto_ms_ - elapsed_ms_ ) {
    elapsed_ms_ += ms_since_last_tick;
    return;
  }

  elapsed_ms_ = 0;
  if ( window_size_ != 0 ) {
    rto_ms_ *= 2;
    ++consecutive_retransmissions_;
  }

  auto& message = outstanding_.front().message;
  message.RST = input_.has_error();
  transmit( message );
}
