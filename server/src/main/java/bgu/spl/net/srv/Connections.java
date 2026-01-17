package bgu.spl.net.srv;


public interface Connections<T> {

    boolean send(int connectionId, T msg);

    void send(String channel, T msg);

    void disconnect(int connectionId);

    void subscribe(String channel, int subId, int connectionId);
    void unsubscribe(String channel, int connectionId);
    boolean addConnectionHandler(int connectionId, ConnectionHandler<T> handler);
}
