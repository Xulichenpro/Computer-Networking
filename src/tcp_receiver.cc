#include "tcp_receiver.hh"

using namespace std;

void TCPReceiver::receive( TCPSenderMessage message )
{
  // Your code here.
  if ( message.RST ) {
    this->reassembler_.set_error();
    this->reassembler_.close();
    this->syn_ = false;
    return;
  }

  if ( message.SYN ) {
    this->zero_point_ = message.seqno;
    this->syn_ = true;
    this->fin_ = false;
  }

  if ( this->syn_ ) {
    uint64_t first_index = message.seqno.unwrap( this->zero_point_, this->reassembler().get_next_index() + 1 ) - 1;
    if ( message.SYN )
      first_index = 0; // handle the overflow when receive both syn and payload
    this->reassembler_.insert( first_index, message.payload, message.FIN );
  }

  if ( message.FIN ) {
    // this->reassembler_.close();
    this->fin_ = true;
  }

  if ( this->syn_ && this->fin_ && !this->reassembler().get_next_index() && !this->reassembler_.bytes_pending() ) {
    this->reassembler_.close();
  }

  this->send();

  // if (this->writer().is_closed()){
  //     this->syn_ = false;
  // }
}

TCPReceiverMessage TCPReceiver::send() const
{
  optional<Wrap32> index {};
  if ( this->syn_ ) {
    index = Wrap32::wrap( this->reassembler().get_next_index() + 1, this->zero_point_ );
    if ( this->fin_ && this->writer().is_closed() ) {
      index = Wrap32::wrap( this->reassembler().get_next_index() + 2, this->zero_point_ );
    }
  }

  uint16_t capacity = (uint16_t)( this->writer().available_capacity() );
  if ( this->writer().available_capacity() > 65535 )
    capacity = 65535;

  TCPReceiverMessage message( index, capacity, this->reader().has_error() || this->writer().has_error() );
  return message;
}
